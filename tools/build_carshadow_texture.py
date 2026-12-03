#!/usr/bin/env python3
"""Convert checksum-pinned original GC CARSHADOW pixels into private Tex3DS."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
from PIL import Image
from nfs_tpk import parse
from perf_tiling import IMAGE,tiled_rgba8

GLOBAL_SHA='b1329f35739503b13cff4838766f511b1f5e8fec28d37112da9efbc63cb0438a'
PIXEL_SHA='ec1869efe8dde135c299fecfd63abd16fd862240b6f23aceee25ca19365413b2'
def sha(b):return hashlib.sha256(b).hexdigest()
def build(a):
    raw=a.globalb.read_bytes()
    if sha(raw)!=GLOBAL_SHA:raise ValueError('Expected original supplied GLOBALB source')
    selected=[t for t in parse(raw)if t['hash']=='e43d65fb'and t['name']=='CARSHADOW']
    if len(selected)!=1:raise ValueError('Original CARSHADOW selection absent or ambiguous')
    t=selected[0]
    if (t['width'],t['height'],t['alpha_test_mode'],t['blend_mode'])!=(32,32,2,1)or sha(t['rgba'])!=PIXEL_SHA:
        raise ValueError('Original CARSHADOW pixels/state differ')
    manifest_raw=(a.decoded/'manifest.json').read_bytes();rows=json.loads(manifest_raw)
    rows=[r for r in rows if r['hash']=='e43d65fb'and r['name']=='CARSHADOW']
    if len(rows)!=1:raise ValueError('Original decoded CARSHADOW identity absent')
    image=Image.open(a.decoded/rows[0]['png']).convert('RGBA')
    if image.size!=(32,32)or sha(image.tobytes())!=PIXEL_SHA or image.tobytes()!=t['rgba']:
        raise ValueError('Decoded source PNG differs from original bank pixels')
    a.destination.mkdir(parents=True,exist_ok=True);image.save(a.destination/'carshadow.png')
    env=os.environ.copy()
    for key in ('DOCKER_HOST','DOCKER_CONTEXT','DOCKER_TLS','DOCKER_TLS_VERIFY','DOCKER_CERT_PATH'):env.pop(key,None)
    command='tex3ds -f rgba8 -z none -r -o /shadow/carshadow.raw /shadow/carshadow.png && tex3ds -f rgba8 -z none -o /shadow/carshadow.t3x /shadow/carshadow.png'
    subprocess.run(['docker','--host=unix:///var/run/docker.sock','run','--rm','--network','none','--user',f'{os.getuid()}:{os.getgid()}',
        '--mount',f'type=bind,src={a.destination.resolve()},dst=/shadow',IMAGE,'bash','-lc',command],env=env,check=True)
    expected=tiled_rgba8(image.tobytes(),32,32);rawtex=(a.destination/'carshadow.raw').read_bytes();native=(a.destination/'carshadow.t3x').read_bytes()
    if len(rawtex)!=4100 or rawtex[0]or int.from_bytes(rawtex[1:4],'little')!=4096 or rawtex[4:]!=expected or not native.endswith(rawtex):
        raise ValueError('Pinned Tex3DS bytes differ from independent original-pixel tiling')
    report=dict(schema=1,name='CARSHADOW',key='e43d65fb',width=32,height=32,source_bank_sha256=GLOBAL_SHA,
        source_rgba_sha256=PIXEL_SHA,decoded_manifest_sha256=sha(manifest_raw),original_alpha_test_mode=2,original_blend_mode=1,
        sdk_image=IMAGE,gpu_bytes_compared=4096,independent_tiling_exact=True,native_sha256=sha(native),
        native_gpu_sha256=sha(expected),limits=['Native sampler transport uses existing linear-mag/nearest-min and clamped edges; full original GX sampler parity is separate',
            'Texture is genuine original art; complete ambient/Keith source geometry, world binding and GPU pixels are separate checks'])
    (a.destination/'texture-manifest.json').write_text(json.dumps(report,indent=2)+'\n');return report
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--globalb',type=Path,required=True)
    p.add_argument('--decoded',type=Path,required=True);p.add_argument('--destination',type=Path,required=True)
    print(json.dumps(build(p.parse_args()),indent=2))
