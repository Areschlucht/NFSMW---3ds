#!/usr/bin/env python3
"""Capture executable/symbol evidence for ordinary car TEXMAP1 ownership.

This is disassembly and initialized data evidence, not a rendered-pixel test.
Private output contains original instructions and must not be published.
"""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
from vehicle_dol import DolImage
from vehicle_ppc_reference import DOL_SHA256

RANGES={
 'ordinary_normal_texgen_matrices':(0x80116cfc,0x30),
 'ordinary_texture_binding':(0x80117108,0x90),
 'normal_postmatrix_startup':(0x80103390,0x48),
 'cube_view_render_and_sphere_build':(0x800ff440,0x138),
 'sphere_constructor':(0x80107160,0x13c),
 'sphere_init':(0x80107328,0x20c),
 'sphere_build':(0x801075dc,0x5c),
 'sphere_conversion':(0x80107ad8,0x800),
 'frontend_texture_callback':(0x800feae4,0x80),
}
SYMBOLS={0x80107160:'__10cSphereMap',0x80107328:'Init__10cSphereMapiiiiii',
 0x801075dc:'BuildSphereMap__10cSphereMap',0x80107ad8:'genSphereMap__10cSphereMapPP9_GXTexObjP9_GXTexObjPvUl',
 0x8010a788:'UpdateCameras__7eEnvMapP8bVector3T1',0x80116ac0:'Render__11eDataRenderP11TextureInfo',
 0x80468050:'SphereMap',0x804661c8:'SpecularMap',0x8041ac48:'pTextureInfoCarSelectEnvMap',
 0x8046ba14:'g_ScreenPositionMatrix',0x8041ac68:'EnableMinimalEnvMap'}

def capture(dol,elf,out):
    import capstone
    raw=dol.read_bytes()
    if hashlib.sha256(raw).hexdigest()!=DOL_SHA256:raise ValueError('Executable identity differs')
    image=DolImage(raw)
    symbols={int(v[0],16):v[2]for line in subprocess.check_output(['nm','-n',str(elf)],text=True).splitlines()if len(v:=line.split())==3 and len(v[0])==8}
    for address,name in SYMBOLS.items():
        if symbols.get(address)!=name:raise ValueError(f'Symbol identity differs at {address:08x}')
    decoder=capstone.Cs(capstone.CS_ARCH_PPC,capstone.CS_MODE_32|capstone.CS_MODE_BIG_ENDIAN)
    decoder.skipdata=True
    ranges={}
    for name,(address,size)in RANGES.items():
        code=image.read(address,size)
        ranges[name]=dict(address=f'{address:08x}',bytes=size,sha256=hashlib.sha256(code).hexdigest(),
            disassembly=[f'{i.address:08x} {i.mnemonic} {i.op_str}'.rstrip()for i in decoder.disasm(code,address)])
    report=dict(schema=1,dol_sha256=DOL_SHA256,elf_sha256=hashlib.sha256(elf.read_bytes()).hexdigest(),
        symbols={f'{a:08x}':n for a,n in SYMBOLS.items()},ranges=ranges,
        initialized_data={'EnableMinimalEnvMap':image.u32(0x8041ac68),'EnableEnvMapFacesNum':[image.u32(0x8041b2d8+i*4)for i in range(2)],
            'frontend_name_format':image.c_string(0x803de118),'frontend_texture_suffix':image.c_string(0x803de120)},
        limits=['Static disassembly/symbol evidence only; no GPU output captured',
            'Capstone does not decode Gekko paired-single opcodes correctly; do not infer paired math from these labels',
            'Sphere render target pixels depend on actual six scene views and original cube conversion, not names of sky assets'])
    out.parent.mkdir(parents=True,exist_ok=True);out.write_text(json.dumps(report,indent=2)+'\n');return report

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--dol',type=Path,required=True);p.add_argument('--elf',type=Path,required=True);p.add_argument('--output',type=Path,required=True)
    a=p.parse_args();r=capture(a.dol,a.elf,a.output);print(json.dumps({'ranges':len(r['ranges']),'initialized_data':r['initialized_data']}))
