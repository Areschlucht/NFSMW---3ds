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
def build(a, *, key='e43d65fb', name='CARSHADOW', side=32, pixel_sha=PIXEL_SHA, stem='carshadow'):
    raw=a.globalb.read_bytes()
    if sha(raw)!=GLOBAL_SHA:raise ValueError('Expected original supplied GLOBALB source')
    selected=[t for t in parse(raw)if t['hash']==key and t['name']==name]
    if len(selected)!=1:raise ValueError('Original shadow selection absent or ambiguous')
    t=selected[0]
    if (t['width'],t['height'],t['alpha_test_mode'],t['blend_mode'])!=(side,side,2,1)or sha(t['rgba'])!=pixel_sha:
        raise ValueError('Original shadow pixels/state differ')
    manifest_raw=(a.decoded/'manifest.json').read_bytes();rows=json.loads(manifest_raw)
    rows=[r for r in rows if r['hash']==key and r['name']==name]
    if len(rows)!=1:raise ValueError('Original decoded shadow identity absent')
    image=Image.open(a.decoded/rows[0]['png']).convert('RGBA')
    if image.size!=(side,side)or sha(image.tobytes())!=pixel_sha or image.tobytes()!=t['rgba']:
        raise ValueError('Decoded source PNG differs from original bank pixels')
    a.destination.mkdir(parents=True,exist_ok=True);image.save(a.destination/(stem+'.png'))
    env=os.environ.copy()
    for key in ('DOCKER_HOST','DOCKER_CONTEXT','DOCKER_TLS','DOCKER_TLS_VERIFY','DOCKER_CERT_PATH'):env.pop(key,None)
    if stem not in ('carshadow','shadowramp'):raise ValueError('Unsupported native shadow output')
    command=f'tex3ds -f rgba8 -z none -r -o /shadow/{stem}.raw /shadow/{stem}.png && tex3ds -f rgba8 -z none -o /shadow/{stem}.t3x /shadow/{stem}.png'
    subprocess.run(['docker','--host=unix:///var/run/docker.sock','run','--rm','--network','none','--user',f'{os.getuid()}:{os.getgid()}',
        '--mount',f'type=bind,src={a.destination.resolve()},dst=/shadow',IMAGE,'bash','-lc',command],env=env,check=True)
    expected=tiled_rgba8(image.tobytes(),side,side);rawtex=(a.destination/(stem+'.raw')).read_bytes();native=(a.destination/(stem+'.t3x')).read_bytes()
    if len(rawtex)!=4+len(expected) or rawtex[0]or int.from_bytes(rawtex[1:4],'little')!=len(expected) or rawtex[4:]!=expected or not native.endswith(rawtex):
        raise ValueError('Pinned Tex3DS bytes differ from independent original-pixel tiling')
    report=dict(schema=1,name=name,key=key,width=side,height=side,source_bank_sha256=GLOBAL_SHA,
        source_rgba_sha256=pixel_sha,decoded_manifest_sha256=sha(manifest_raw),original_alpha_test_mode=2,original_blend_mode=1,
        sdk_image=IMAGE,gpu_bytes_compared=len(expected),independent_tiling_exact=True,native_sha256=sha(native),
        native_gpu_sha256=sha(expected),limits=['Native sampler transport uses existing linear-mag/nearest-min and clamped edges; full original GX sampler parity is separate',
            'Texture is genuine original art; complete ambient/Keith source geometry, world binding and GPU pixels are separate checks'])
    (a.destination/'texture-manifest.json').write_text(json.dumps(report,indent=2)+'\n');return report
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--globalb',type=Path,required=True)
    p.add_argument('--decoded',type=Path,required=True);p.add_argument('--destination',type=Path,required=True)
    print(json.dumps(build(p.parse_args()),indent=2))
