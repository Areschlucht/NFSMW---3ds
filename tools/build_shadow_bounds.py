#!/usr/bin/env python3
"""Bind original stored part-header bounds to actual current native car scenes.

Selection is the explicit scene.json list, not an inferred full RideInfo/LOD
policy. Original geometry, scene/NFM identity and every model header are kept
in the private manifest. No source vertices or game data enter Git.
"""
import argparse
from collections import OrderedDict
import hashlib
import json
import math
from pathlib import Path
import struct
import zlib
from car_traffic_tires import source_car_usage

MODELS=('BMWM3GTRE46','COBALTSS','GTI','IS300','PUNTO')
BMW_SHA='03d1dc2ed47850a39c3cf75fd883783bcf03712ece3f43280f0160ee94c9fcae'
PROVISIONAL={f'PROVISIONAL_TIRE_{n}':'BMWM3GTRE46_KIT00_FRONT_TIRE_B'
    for n in ('FRONT_LEFT','REAR_LEFT','FRONT_RIGHT','REAR_RIGHT')}
def sha(b):return hashlib.sha256(b).hexdigest()
def chunks(data,start,end):
    while start<end:
        if start+8>end:raise ValueError('Short original geometry chunk')
        kind,size=struct.unpack_from('<2I',data,start);stop=start+8+size
        if stop>end:raise ValueError('Original geometry chunk exceeds parent')
        yield kind,start,stop;start=stop
def headers(raw):
    result={}
    for kind,a,b in chunks(raw,0,len(raw)):
        if kind!=0x80134000:continue
        for tag,c,d in chunks(raw,a+8,b):
            if tag!=0x80134010:continue
            child=[(u,v)for t,u,v in chunks(raw,c+8,d)if t==0x134011]
            if len(child)!=1:raise ValueError('Ambiguous original model header')
            h,end=child[0];h+=8
            if h+161>end:raise ValueError('Short original model header')
            stop=raw.find(b'\0',h+160,end)
            if stop<0:raise ValueError('Unterminated original model name')
            name=raw[h+160:stop].decode('ascii')
            if name in result:raise ValueError('Ambiguous original model name')
            bounds=struct.unpack_from('<3f',raw,h+32)+struct.unpack_from('<3f',raw,h+48)
            if not all(math.isfinite(x)for x in bounds)or any(bounds[k]>bounds[k+3]for k in range(3)):
                raise ValueError('Invalid original stored model bounds')
            result[name]=dict(name=name,model_offset=c,model_bytes=d-c,header_offset=h,header_bytes=end-h,
                minimum_source=list(bounds[:3]),maximum_source=list(bounds[3:]),header_sha256=sha(raw[h:end]))
    return result

def build(model,scene_dir,entry,candidates,destination,car_info,car_info_crc):
    scene_raw=(scene_dir/'scene.json').read_bytes();scene=json.loads(scene_raw)
    body=(scene_dir/'body.nfm').read_bytes()
    if len(body)<32 or body[:4]!=b'NFM1' or struct.unpack_from('<I',body,24)[0]!=zlib.crc32(body[32:]):
        raise ValueError('Invalid native scene identity')
    if scene.get('body_sha256',sha(body))!=sha(body):raise ValueError('Scene metadata does not bind actual native body')
    raw=(candidates/entry['file']).read_bytes()
    if sha(raw)!=entry['sha256']:raise ValueError('Original geometry differs')
    source_sha=scene['original_normals']['source_geometry_sha256']if model=='BMWM3GTRE46'else scene['source_geometry']['source_sha256']
    if sha(raw)!=source_sha or model=='BMWM3GTRE46'and source_sha!=BMW_SHA:raise ValueError('Scene source geometry differs')
    inventory=headers(raw);selection=OrderedDict();adapters=[]
    for part in scene['parts']:
        original=part['name'];name=original
        if original.startswith('PROVISIONAL_'):
            if model!='BMWM3GTRE46' or original not in PROVISIONAL or scene['wheel_placement']['method']!=\
                    'BMW body-arch circle fit, not original axle metadata; front tire mesh reused four times':
                raise ValueError('Unknown native provisional source-part mapping')
            name=PROVISIONAL[original];adapters.append(dict(rendered_name=original,original_model=name,
                evidence='build_bmw_scene.build selects exact front tire; fit_bmw_wheels.fit_wheels reuses its geometry four times',
                boundary='Original header retained without inferring an original RideInfo wheel selection or arch-fit bbox'))
        if name not in inventory:raise ValueError('Selected original header absent: '+name)
        h=inventory[name]
        if 'source_model_offset'in part and part['source_model_offset']!=h['model_offset']:
            raise ValueError('Scene model offset differs from original header')
        if name not in selection:selection[name]=dict(h,occurrences=0,provisional_source_map=False)
        selection[name]['occurrences']+=1;selection[name]['provisional_source_map']|=name!=original
    if not selection or len(selection)>128:raise ValueError('Invalid original part selection count')
    low=[3.4028234663852886e38]*3;high=[-3.4028234663852886e38]*3;records=[]
    for r in selection.values():
        name=r['name'].encode('ascii')
        if len(name)>63:raise ValueError('Native header name budget exceeded')
        for k in range(3):
            if r['minimum_source'][k]<low[k]:low[k]=r['minimum_source'][k]
            if r['maximum_source'][k]>high[k]:high[k]=r['maximum_source'][k]
        records.append(struct.pack('<64s4I6f32s6I',name,r['model_offset'],r['model_bytes'],r['header_offset'],r['header_bytes'],
            *r['minimum_source'],*r['maximum_source'],bytes.fromhex(r['header_sha256']),r['occurrences'],int(r['provisional_source_map']),0,0,0,0))
    payload=b''.join(records);body_crc=struct.unpack_from('<I',body,24)[0]
    packet=bytearray(struct.pack('<4s7I6f',b'NHB1',1,128+len(payload),0,body_crc,len(records),160,1|(2 if adapters else 0),*low,*high)+
        bytes.fromhex(source_sha)+hashlib.sha256(scene_raw).digest()+struct.pack('<2I',car_info['record'],car_info_crc)+payload)
    struct.pack_into('<I',packet,12,zlib.crc32(packet[16:]))
    out=destination/model;out.mkdir(parents=True,exist_ok=True);(out/'body.nhb').write_bytes(packet)
    report=dict(model=model,scene_crc=f'{body_crc:08x}',native_body_sha256=sha(body),scene_metadata_sha256=sha(scene_raw),
        source_geometry=dict(entry,sha256=source_sha),native_sha256=sha(packet),minimum_source=low,maximum_source=high,
        source_parts=list(selection.values()),adapter_mappings=adapters,scope='Actual currently-rendered source-part header union',
        source_car_type=car_info['record'],car_info_provenance=car_info,car_info_crc=f'{car_info_crc:08x}',
        original_recipe_selection_proven=False,
        limits=['No NFM normalization cube, derived vertex bbox or BND collision box is used',
            'Original RideInfo/factory selected-part and bestLOD providers remain separate',
            'Source tire/brake header bounds are unioned directly, as the original GetBoundingBox/Expand path; native mount adapters are not baked into headers'])
    (out/'manifest.json').write_text(json.dumps(report,indent=2)+'\n');return report

def main(a):
    entries=json.loads((a.candidates/'manifest.json').read_text())['entries'];reports=[]
    car_bytes=(a.research/'v018-decoded/GLOBAL-GLOBALB_VM_NGC.BUN').read_bytes()
    car_info=source_car_usage(car_bytes);car_info_crc=zlib.crc32(car_bytes)
    for model in MODELS:
        selected=[e for e in entries if e['candidate_name']==f'CARS\\{model}\\GEOMETRY.BIN']
        if len(selected)!=1:raise ValueError('Ambiguous original geometry package')
        scene=a.research/('bmw/scene-v0.18-source-normals'if model=='BMWM3GTRE46'else'starter-cars/native-v2/'+model)
        reports.append(build(model,scene,selected[0],a.candidates,a.destination,car_info[model],car_info_crc))
    result=dict(schema=1,models=[dict(model=r['model'],source_parts=len(r['source_parts']),scene_crc=r['scene_crc'],
        minimum_source=r['minimum_source'],maximum_source=r['maximum_source'])for r in reports],scope='Current explicit scenes, not whole original factory/RideInfo selection')
    (a.destination/'manifest.json').write_text(json.dumps(result,indent=2)+'\n');return result
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--research',type=Path,required=True)
    p.add_argument('--candidates',type=Path,required=True);p.add_argument('--destination',type=Path,required=True)
    print(json.dumps(main(p.parse_args()),indent=2))
