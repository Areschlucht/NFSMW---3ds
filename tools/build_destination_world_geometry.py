#!/usr/bin/env python3
"""Export original GIcon geometry and its exact referenced texture privately.

This does not replace the particle emitter or scroll animation with invented
parameters. Static geometry is independently usable by the existing NFM reader.
"""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import zlib
from vehicle_dol import DolImage
from vehicle_ppc_reference import DOL_SHA256
from car_geometry_diagnostics import chunks
from decode_world import decode_model
from nfs_tpk import parse
from build_frontend_platforms import native_scene, convert_native
from stage_opening_runtime import body_origin

INGAMEA_SHA='0e3543f534cb94b113168a1b5f6b7a7224b32d12986fb18253b937f16c293d79'
GLOBALB_SHA='b1329f35739503b13cff4838766f511b1f5e8fec28d37112da9efbc63cb0438a'
def sha(b):return hashlib.sha256(b).hexdigest()

def build(dol,ingamea,globalb,output):
    raw=dol.read_bytes();art=ingamea.read_bytes();shared=globalb.read_bytes()
    if sha(raw)!=DOL_SHA256 or sha(art)!=INGAMEA_SHA or sha(shared)!=GLOBALB_SHA:raise ValueError('Unexpected original source')
    image=DolImage(raw);table=image.read(0x8041d3dc,204)
    models={}
    for kind,start,end in chunks(art,0,len(art)):
        if kind!=0x80134000:continue
        for k,a,b in chunks(art,start+8,end):
            if k!=0x80134010:continue
            m=decode_model(art,a+8,b,allow_triangle_statistic_mismatch=True)
            models[int(m['hash'],16)]=(m,a,b)
    textures={}
    for name,bundle in (('GLOBAL-INGAMEA.BUN',art),('GLOBAL-GLOBALB.BUN',shared)):
        for t in parse(bundle):textures[t['hash']]=dict(t,source_bundle=name)
    if output.exists():raise FileExistsError(output)
    output.mkdir(parents=True);scenes=[];bindings=[]
    for icon_type,geometry,effect in struct.iter_unpack('>3I',table):
        binding=dict(icon_type=icon_type,geometry_hash=f'{geometry:08x}',emitter_hash=f'{effect:08x}')
        if geometry in models:
            model,start,end=models[geometry]
            name=f'ICON_{icon_type:02d}';dest=output/name;dest.mkdir()
            info=native_scene([model],textures,dest)
            # Existing Mesh.origin reader expects centred positions. Repack
            # the already decoded native vertices reversibly, then bind NVO1.
            bounds=info['source_bounds_viewer'];center=[(bounds[0][i]+bounds[1][i])/2 for i in range(3)]
            half=max(bounds[1][i]-bounds[0][i] for i in range(3))/2
            packet=bytearray((dest/'platform.nfm').read_bytes())
            count,batches,nt=struct.unpack_from('<3I',packet,8);at=32+16*(batches+nt)
            scale=info['normalization_scale_world']
            for v in range(count):
                xyz=struct.unpack_from('<3f',packet,at+48*v)
                struct.pack_into('<3f',packet,at+48*v,*[(xyz[i]*scale-center[i])/half for i in range(3)])
            struct.pack_into('<I',packet,24,zlib.crc32(packet[32:]))
            (dest/'platform.nfm').write_bytes(packet)
            info['normalization_scale_world']=half;info['normalization_origin_viewer']=center
            info['nfm_sha256']=sha(packet)
            (dest/'marker.origin').write_bytes(body_origin(packet,info,half))
            scene=dict(platform=name,source_name=model['name'],source_model_offset=start,
                       source_model_bytes=end-start,source_model_sha256=sha(art[start:end]),
                       source_geometry_hash=f'{geometry:08x}',source_header_matrix_applied=False,
                       **info)
            (dest/'scene.json').write_text(json.dumps(scene,indent=2)+'\n')
            scenes.append(scene);binding.update(directory=name,source_name=model['name'],native_file=name+'/platform.nfm',
                                               normalization_scale_world=scene['normalization_scale_world'])
        bindings.append(binding)
    manifest=dict(source_dol_sha256=DOL_SHA256,source_ingamea_sha256=INGAMEA_SHA,
                  source_globalb_sha256=sha(shared),table_address='8041D3DC',table_bytes=204,
                  table_sha256=sha(table),bindings=bindings,
                  limits=['Original static geometry/color/UV/texture export only',
                          'GIcon rotation/scale owner, OBJ_CHECKPOINT_SCROLL animation and particle emitter not activated',
                          'Native exporter creates flat geometry normals; source vertex colors and triangles retained',
                          'Original source header matrices retained as provenance but not applied without consumer proof'])
    (output/'bindings.json').write_text(json.dumps(manifest,indent=2)+'\n')
    (output/'summary.json').write_text(json.dumps(dict(platforms=[dict(name=s['platform'])for s in scenes]),indent=2)+'\n')
    return dict(models=len(scenes),triangles=sum(s['triangles']for s in scenes),bindings=len(bindings))

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for name in ('dol','ingamea','globalb','output'):p.add_argument('--'+name,type=Path,required=True)
    p.add_argument('--convert',action='store_true');a=p.parse_args()
    report=build(a.dol,a.ingamea,a.globalb,a.output)
    if a.convert:report['native_textures']=convert_native(a.output)
    print(json.dumps(report,indent=2))
