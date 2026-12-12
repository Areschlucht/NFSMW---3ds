#!/usr/bin/env python3
"""Bind original packed car-light inputs to the existing expanded NFM meshes.

Raw position and normal integers are read directly from the original geometry
arrays. Neither normalized NFM positions nor fitted wheel vertices are inverted
to invent source integers. Existing preview attachments remain explicit adapter
matrices; they are not described as recovered original wheel assembly.
"""
import argparse
from collections import OrderedDict
import hashlib
import json
import math
from pathlib import Path
import struct
import zlib

from build_starter_cars import geometry_parts
from car_geometry_expanded import unique_children
from car_geometry_diagnostics import chunks
from decode_brakes import decode
from fit_bmw_wheels import fit_wheels

CARS=('BMWM3GTRE46','COBALTSS','GTI','IS300','PUNTO')
CARSKIN=0xd6d6080a


def sha(data):return hashlib.sha256(data).hexdigest()


def layouts(raw):
    roots=list(chunks(raw,0,len(raw)))
    if not roots or roots[0][0]!=0x80134000:raise ValueError('Not a geometry package')
    result={}
    for kind,start,end in chunks(raw,roots[0][1]+8,roots[0][2]):
        if kind!=0x80134010:continue
        fields=unique_children(raw,start+8,end);h,he=fields[0x134011];h+=8
        name=raw[h+160:he].split(b'\0',1)[0].decode('ascii')
        g,ge=fields[0x80134100];leaves=unique_children(raw,g+8,ge)
        meta=(leaves[0x134800][0]+23)&~15;table=(leaves[0x134801][0]+23)&~15;blob=(leaves[0x134802][0]+39)&~31
        fmt,count=struct.unpack_from('>H2xH',raw,meta)
        size,po,no,co,uvo=struct.unpack_from('>5I',raw,meta+8)
        if fmt!=22 or blob+size>leaves[0x134802][1]or table+count*16>leaves[0x134801][1]:raise ValueError('Unsupported raw source arrays')
        a,b=fields[0x134013];refs=list(struct.iter_unpack('<2I',raw[a+8:b]));descriptors=[];triangles=[]
        for i in range(count):
            at=table+i*16;d=raw[at:at+16]
            if d[11]>=len(refs):raise ValueError('Shader descriptor outside reference table')
            key,word1=refs[d[11]]
            descriptors.append(dict(offset=at,flags=d[12],format=d[13],shader=key,word1=word1,
                source_strip_flags=int.from_bytes(d[6:8],'big'),raw=d.hex()))
            off=struct.unpack_from('>I',d)[0];n=d[8];flags=d[12];widths=[2 if flags&bit else 1 for bit in(16,8,4,2)]
            compiled=bool(flags&128);stream=widths[:3]+([widths[2]]if compiled else [])+widths[3:]
            cursor=blob+off+(3 if compiled else 0);corners=[]
            for corner in range(n):
                values=[]
                for width in stream:values.append(int.from_bytes(raw[cursor:cursor+width],'big'));cursor+=width
                corners.append(tuple(values)if compiled else tuple(values[:3]+values[2:]))
            for corner in range(n-2):
                a,b,c=corners[corner:corner+3]
                if corner%2:a,b=b,a
                if len({a[0],b[0],c[0]})==3:triangles.append((i,(a,b,c)))
        if name in result:raise ValueError('Duplicate original part name')
        result[name]=dict(name=name,offset=start,bytes=end-start,blob=blob,size=size,position_offset=po,normal_offset=no,uv_offset=uvo,
            header_transform=list(struct.unpack_from('<16f',raw,h+64)),descriptors=descriptors,triangles=triangles)
    return result


def identity():return [1.,0.,0.,0.,0.,1.,0.,0.,0.,0.,1.,0.,0.,0.,0.,1.]


def transform(p,m):return tuple(sum(p[c]*m[c*4+a]for c in range(3))+m[12+a]for a in range(3))


def nfm(raw):
    magic,version,nv,nb,nt,size,crc,flags=struct.unpack_from('<4s7I',raw)
    stride=32 if version==1 else 48
    if magic!=b'NFM1'or version not in(1,2)or flags or size!=len(raw)-32 or zlib.crc32(raw[32:])!=crc or size!=nt*16+nb*16+nv*stride:
        raise ValueError('Expected validated current source-normal NFM')
    return dict(vertex_count=nv,batches=[struct.unpack_from('<4I',raw,32+nt*16+i*16)for i in range(nb)],
        textures=[struct.unpack_from('<I',raw,32+i*16)[0]for i in range(nt)],vertices=raw[32+(nt+nb)*16:],crc=crc,stride=stride)


def source_vertex(raw,layout,position_index,normal_index):
    p=layout['blob']+layout['position_offset']+position_index*6
    n=layout['blob']+layout['normal_offset']+normal_index*4
    end=layout['blob']+layout['size']
    if p<layout['blob']or p+6>end or n<layout['blob']or n+4>end:raise ValueError('Raw vertex index exceeds original array')
    return struct.unpack_from('>3h',raw,p),struct.unpack_from('>3b',raw,n)


def candidate(candidates,car):
    manifest=json.loads((candidates/'manifest.json').read_text())
    rows=[r for r in manifest['entries']if r['candidate_name']==f'CARS\\{car}\\GEOMETRY.BIN']
    if len(rows)!=1:raise ValueError('Missing/ambiguous original geometry '+car)
    row=rows[0];raw=(candidates/row['file']).read_bytes()
    if sha(raw)!=row['sha256']or len(raw)!=row['bytes']:raise ValueError('Original geometry identity differs')
    return raw,row


def geometry_instances(car,raw,scene,meshes,candidates):
    instances=[]
    if car=='BMWM3GTRE46':
        models=decode(raw,lod='B')
        static=[m for m in models if not any(s in m['name']for s in ('DAMAGE0','DRIVER','TIRE','BRAKE_B'))]
        body=next(m for m in models if m['name']=='BMWM3GTRE46_KIT00_BODY_B')
        tire=next(m for m in models if m['name']=='BMWM3GTRE46_KIT00_FRONT_TIRE_B')
        wheels,fit=fit_wheels(body,tire)
        for m in static:instances.append((m,m['name'],identity(),0,0))
        inner=min(p[1]for p in tire['positions'])
        for i,(m,arch)in enumerate(zip(wheels,fit['arch_fits'])):
            side=arch['side'];matrix=identity();matrix[0]=matrix[5]=-side
            matrix[12:15]=[arch['center_x'],side*(arch['outer_y']-.01+inner),fit['common_axle_height']]
            instances.append((m,tire['name'],matrix,i+1,2))
        return instances
    source,models=geometry_parts(meshes,candidates,car)
    if source['source_sha256']!=sha(raw):raise ValueError('Source model inventory identity differs')
    static=[m for m in models if not any(s in m['name']for s in ('_TIRE_','_BRAKE_'))]
    tire=[m for m in models if '_FRONT_TIRE_'in m['name']]
    if len(tire)!=1:raise ValueError('Ambiguous original front tire')
    mounts=scene['wheel_mounts']['value']['values']
    for m in static:instances.append((m,m['name'],identity(),0,0))
    for i,mount in enumerate(mounts):
        side=1 if mount[1]>0 else -1;matrix=identity();matrix[0]=matrix[5]=-side;matrix[12:15]=mount[:3]
        instances.append((tire[0],tire[0]['name'],matrix,i+1,1))
        brakes=[m for m in models if ('_FRONT_BRAKE_'if i<2 else '_REAR_BRAKE_')in m['name']]
        if len(brakes)>1:raise ValueError('Ambiguous original brake')
        if brakes:instances.append((brakes[0],brakes[0]['name'],matrix,i+1,1))
    return instances


def triangles(model,bmw):
    if bmw:
        for face,uv,normal,strip in zip(model['faces'],model['face_uv_indices'],model['face_normal_indices'],model['face_strip_indices']):
            yield strip,list(zip(face,normal,uv))
    else:
        for tri in model['triangles']:yield tri['strip'],[(c[0],c[1],c[4])for c in tri['corners']]


def build_car(car,raw,body,rig,scene,meshes,candidates,destination,format_version=1):
    if format_version not in(1,2):raise ValueError('Unsupported harmonic raw format')
    source=layouts(raw);ref=nfm(body);instances=geometry_instances(car,raw,scene,meshes,candidates)
    groups=OrderedDict();parts=[]
    for part_index,(model,original_name,matrix,wheel,flags)in enumerate(instances):
        layout=source[original_name]
        parts.append(dict(index=part_index,name=original_name,instance_name=model['name'],wheel_group=wheel,adapter_flags=flags,
            source_model_offset=layout['offset'],source_model_bytes=layout['bytes'],source_header_transform=layout['header_transform'],
            current_adapter_transform=matrix,descriptors=layout['descriptors']))
        decoded_triangles=list(triangles(model,car=='BMWM3GTRE46'))
        if len(decoded_triangles)!=len(layout['triangles']):raise ValueError('Original descriptor triangle expansion differs')
        for (strip,indices),(source_strip,source_corners)in zip(decoded_triangles,layout['triangles']):
            if strip!=source_strip or indices!=[(v[0],v[1],v[4])for v in source_corners]:raise ValueError('Original source corner-index stream differs')
            descriptor=layout['descriptors'][strip]
            if car=='BMWM3GTRE46':
                positions=[model['positions'][c[0]]for c in indices];uvs=model['texcoords']
            else:
                positions=[transform(model['positions'][c[0]],matrix)for c in indices];uvs=model['uv']
            a=[positions[1][k]-positions[0][k]for k in range(3)];b=[positions[2][k]-positions[0][k]for k in range(3)]
            if not sum(v*v for v in(a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0])):continue
            key=(int(model['strips'][strip]['texture_hash'],16),wheel);vertices=groups.setdefault(key,[])
            for corner,(pi,ni,ui)in enumerate(indices):
                packed_position,packed_normal=source_vertex(raw,layout,pi,ni)
                original_p=tuple(v/2048 for v in packed_position);original_n=tuple(v/64 for v in packed_normal)
                rebuilt=transform(original_p,matrix)
                if max(abs(x-y)for x,y in zip(rebuilt,positions[corner]))>1e-14:raise ValueError('Current adapter does not reproduce source instance')
                current_n=(matrix[0]*original_n[0],matrix[5]*original_n[1],original_n[2])
                p=positions[corner];viewer=(p[0],p[2],-p[1]);normal=(current_n[0],current_n[2],-current_n[1])
                selected=0x93c0eaf6 if car=='BMWM3GTRE46'and descriptor['shader']==CARSKIN else 0 if descriptor['shader']==CARSKIN else descriptor['shader']
                vertices.append(dict(viewer=viewer,normal=normal,uv=uvs[ui],raw_position=packed_position,raw_normal=packed_normal,
                    part=part_index,position_index=pi,normal_index=ni,strip=strip,material=descriptor['shader'],selected_material=selected,
                    colour0_index=source_corners[corner][2],colour1_index=source_corners[corner][3],uv_index=ui,
                    descriptor_word=descriptor['flags']|(descriptor['format']<<8),source_strip_flags=descriptor['source_strip_flags']))
    flat=[v for rows in groups.values()for v in rows]
    if len(flat)!=ref['vertex_count']or len(groups)!=len(ref['batches']):raise ValueError('Current NFM expansion count differs')
    bounds=[[min(v['viewer'][a]for v in flat)for a in range(3)],[max(v['viewer'][a]for v in flat)for a in range(3)]]
    center=[(bounds[0][a]+bounds[1][a])*.5 for a in range(3)];half=max(bounds[1][a]-bounds[0][a]for a in range(3))*.5
    cursor=0;rows=[];unresolved=0
    for (texture,wheel),vertices in groups.items():
        batch=ref['batches'][len(rows)]
        if batch[:2]!=(cursor,len(vertices))or ref['textures'][batch[2]]!=texture or batch[3]:raise ValueError('Current NFM batch ordering differs')
        for v in vertices:
            expected=struct.pack('<8f',*[(v['viewer'][a]-center[a])/half for a in range(3)],*v['normal'],*v['uv'])
            if expected!=ref['vertices'][cursor*ref['stride']:cursor*ref['stride']+32]:raise ValueError(f'Current NFM source corner differs {car}:{cursor}')
            cursor+=1;unresolved+=v['selected_material']==0
        rows.append(dict(first=batch[0],count=batch[1],texture=f'{texture:08x}',wheel_group=wheel))
    packed_parts=bytearray()
    for part in parts:
        name=part['name'].encode('ascii')
        if len(name)>47:raise ValueError('Part name exceeds packet contract')
        packed_parts+=struct.pack('<48s4I16f16d',name,part['source_model_offset'],part['source_model_bytes'],part['wheel_group'],part['adapter_flags'],
            *part['source_header_transform'],*part['current_adapter_transform'])
    if format_version==1:
        packed_vertices=b''.join(struct.pack('<3h3bBH2I6H',*v['raw_position'],*v['raw_normal'],0,v['part'],v['selected_material'],v['material'],v['position_index'],v['normal_index'],v['colour0_index'],v['colour1_index'],v['uv_index'],v['descriptor_word'])for v in flat)
    else:
        if len(parts)>128:raise ValueError('NHR2 part index exceeds byte contract')
        packed_vertices=b''.join(struct.pack('<3h3bBBB2I6H',*v['raw_position'],*v['raw_normal'],v['source_strip_flags']&255,v['part'],v['source_strip_flags']>>8,v['selected_material'],v['material'],v['position_index'],v['normal_index'],v['colour0_index'],v['colour1_index'],v['uv_index'],v['descriptor_word'])for v in flat)
    data=bytearray(160)+packed_parts+packed_vertices
    struct.pack_into('<4s15I',data,0,b'NHR1'if format_version==1 else b'NHR2',format_version,len(data),0,len(flat),len(parts),256,32,160,160+len(packed_parts),ref['crc'],0,0,0,0,0)
    data[64:96]=bytes.fromhex(sha(raw));data[96:128]=bytes.fromhex(sha(body));data[128:160]=bytes.fromhex(sha(rig));struct.pack_into('<I',data,12,zlib.crc32(data[16:]))
    destination.mkdir(parents=True,exist_ok=True);(destination/'body.nhr').write_bytes(data)
    report=dict(schema=1,format_version=format_version,id=car,vertices=len(flat),parts=parts,batches=rows,bytes=len(data),native_sha256=sha(data),source_geometry_sha256=sha(raw),body_nfm_sha256=sha(body),wheel_rig_sha256=sha(rig),
        bitwise_current_position_normal_uv_matches=cursor,unresolved_carskin_vertices=unresolved,normalization_center_viewer=center,normalization_half_extent=half,
        layout='NHR1 header160; part256(original transformF32+currentadapterF64); expandedvertex32(<3h3bBH2I6H:rawPOS16/NRM8,pad,part,selectedmaterial,originalmaterial,position/normal/colour0/colour1/uv indices,descriptorflagsformat)',
        material_binding='BMW canonicalCARSKIN→METPAINTSILVER is sourceproved; starterCARSKIN selected_material0 pending actual source paint selection',
        limits=['Raw integers are original array bytes, not normalized/fitted-geometry inversions','Header transforms retained for provenance and are not applied again to current art',
            'BMW wheel adapters remain existing provisional arch fits; starterwheel adapters use supplied TireOffsets but not complete original tire/hub assembly',
            'Current global vertex deduplication may merge different material/part inputs; consume expanded mapping before any lighting-aware deduplication'])
    if format_version==2:
        report['layout']='NHR2 header160/part256/corner32; cornerbyte9=originalStripFlagsLow,byte10=part,byte11=originalStripFlagsHigh; all other offsets unchanged'
        report['corner_source_descriptors']=[v['strip']for v in flat]
        report['strip_flags_source']='Original eStripEntry.Flags BE16 at descriptor+6, not VertexDescription byte12 or material inference'
    (destination/'manifest.json').write_text(json.dumps(report,indent=2)+'\n');return report


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--research',type=Path,default=Path('/workspace/port-research'));p.add_argument('--stage',type=Path,required=True);p.add_argument('--bmw-geometry',type=Path,required=True);p.add_argument('--output',type=Path,required=True)
    p.add_argument('--format-version',type=int,choices=(1,2),default=1,help='NHR1 compatibility or NHR2 with original eStripEntry.Flags')
    a=p.parse_args();reports=[]
    if a.output.exists():raise ValueError('Use a new private output directory')
    for car in CARS:
        if car=='BMWM3GTRE46':raw=a.bmw_geometry.read_bytes();base=a.research/'bmw/scene-v0.18-source-normals';mesh=a.stage
        else:raw,_=candidate(a.research/'all-car-candidates',car);base=a.research/'starter-cars/native-v2'/car;mesh=a.stage/'cars'/car
        report=build_car(car,raw,(mesh/'body.nfm').read_bytes(),(mesh/'wheels.nwa').read_bytes(),json.loads((base/'scene.json').read_text()),
            a.research/'car-model-expansion-v2',a.research/'all-car-candidates',a.output/car,a.format_version)
        reports.append({k:report[k]for k in('id','vertices','bytes','native_sha256','bitwise_current_position_normal_uv_matches','unresolved_carskin_vertices')})
    (a.output/'manifest.json').write_text(json.dumps({'schema':1,'cars':reports},indent=2)+'\n');print(json.dumps(reports,indent=2))


if __name__=='__main__':main()
