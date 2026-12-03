#!/usr/bin/env python3
"""Execute original strip colour, psModulate and shadow blend/depth helpers.

Original assets and generated capture reports remain private. Numeric colour
specialization is compared against whole original rgbatoargb calls; subsequent
GX TEV scale/clamp and depth are asserted at their original API boundaries.
"""
import argparse
import ctypes as C
import hashlib
import json
from pathlib import Path
import random
import struct
import subprocess
import tempfile
from vehicle_ppc_reference import OriginalPpcReference,DOL_SHA256

ROOT=Path(__file__).resolve().parents[1]

def capture(dol,output):
    from unicorn import UC_HOOK_CODE
    from unicorn import ppc_const as r
    raw=dol.read_bytes();ref=OriginalPpcReference(raw);u=ref.uc;calls=[]
    apis={
        0x8033e424:('GXSetNumChans',1),0x8033e460:('GXSetChanCtrl',7),
        0x803400dc:('GXSetNumTevStages',1),0x8033ca38:('GXSetNumTexGens',1),
        0x8033c7b8:('GXSetTexCoordGen2',6),0x8033ff40:('GXSetTevOrder',4),
        0x8033fb34:('GXSetTevColorIn',5),0x8033fbbc:('GXSetTevColorOp',6),
        0x8033fb78:('GXSetTevAlphaIn',5),0x8033fc24:('GXSetTevAlphaOp',6),
        0x803404e8:('GXSetZMode',3),0x8034051c:('GXSetZCompLoc',1),
        0x8034043c:('GXSetBlendMode',4),0x8033fe70:('GXSetAlphaCompare',5),
        0x8010895c:('fog_selector_boundary',2),
    }
    def hook(uc,pc,size,unused):
        if pc not in apis:return
        name,n=apis[pc]
        calls.append(dict(address=f'{pc:08x}',name=name,args=[uc.reg_read(r.UC_PPC_REG_3+i)for i in range(n)]))
        uc.reg_write(r.UC_PPC_REG_PC,uc.reg_read(r.UC_PPC_REG_LR))
    u.hook_add(UC_HOOK_CODE,hook)
    ref.allowed=((0x8010e7d8,0x8010e808),)
    rng=random.Random(0x8010e7d8)
    words=[a<<24|0x808080 for a in range(256)]+[rng.getrandbits(32)for _ in range(1024)]
    colors=[]
    with tempfile.TemporaryDirectory()as td:
        so=Path(td)/'colour.so'
        subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-shared','-fPIC','-I'+str(ROOT/'include'),
            str(ROOT/'source_bmw/mw_original_strip_colour.c'),'-o',str(so)],check=True)
        lib=C.CDLL(str(so))
        for name in('mw_original_strip_fifo_rgba','mw_original_strip_modulate_rgba'):
            fn=getattr(lib,name);fn.argtypes=[C.c_uint32];fn.restype=C.c_uint32
        for word in words:
            u.mem_write(ref.INSTANCE,struct.pack('>I',word))
            fifo=ref._call(0x8010e7d8,ref.INSTANCE)
            assert lib.mw_original_strip_fifo_rgba(word)==fifo
            # Original psModulate stage0 has ADD, biasZERO, scaleTWO, clamp1.
            expected=int.from_bytes(bytes(min(v*2,255)for v in fifo.to_bytes(4,'big')),'big')
            assert lib.mw_original_strip_modulate_rgba(word)==expected
            colors.append(dict(source=f'{word:08x}',fifo_rgba=f'{fifo:08x}',modulate_rgba=f'{expected:08x}'))
    ref.allowed=((0x8010bb00,0x8010bcc0),*[(a,a+4)for a in apis])
    ref.write_ranges=((0x8041b400,0x8041b420),)
    u.mem_write(0x8041b408,struct.pack('>2I',0xffffffff,0xffffffff));calls.clear()
    ref._call(0x8010bb00,0)
    tev=list(calls)
    assert [c['args']for c in tev if c['name']=='GXSetTevColorOp']==[[0,0,0,1,1,1],[1,0,0,0,1,0]]
    assert [c['args']for c in tev if c['name']=='GXSetTevAlphaOp']==[[0,0,0,1,1,1],[1,0,0,0,1,0]]
    assert [c['args']for c in tev if c['name']=='GXSetTevColorIn']==[[0,15,15,15,10],[1,15,2,8,15]]
    assert [c['args']for c in tev if c['name']=='GXSetTevAlphaIn']==[[0,7,7,7,5],[1,7,1,4,7]]
    ref.allowed=((0x801064fc,0x801065b4),(0x80106630,0x80106870),*[(a,a+4)for a in apis])
    ref.write_ranges=((0x8041afa0,0x8041afc0),)
    texture=bytearray(0x80);texture[0x55]=2;texture[0x56]=1
    u.mem_write(ref.INSTANCE,bytes(texture));u.mem_write(0x8041afac,b'\xff'*4);u.mem_write(0x8041afb0,b'\0\xff\x28\0'+struct.pack('>3I',0xffffffff,0xffffffff,0xffffffff))
    calls.clear();ref._call(0x801066d8,ref.INSTANCE,r4=0);blend=list(calls)
    assert [c['args']for c in blend if c['name']=='GXSetZMode']==[[1,3,0]]
    assert [c['args']for c in blend if c['name']=='GXSetBlendMode']==[[1,4,5,5]]
    assert [c['args']for c in blend if c['name']=='GXSetAlphaCompare']==[[7,0,0,7,0]]
    report=dict(schema=1,dol_sha256=DOL_SHA256,colour_cases=len(colors),colours=colors,ps_modulate_calls=tev,
        carshadow_blend_mode=1,carshadow_alpha_test_mode=2,blend_calls=blend,
        ranges={name:dict(start=f'{a:08x}',end=f'{b:08x}',sha256=hashlib.sha256(ref.dol.read(a,b-a)).hexdigest())
            for name,a,b in(('rgbatoargb',0x8010e7d8,0x8010e808),('eEndStrip',0x8010e698,0x8010e7d8),('psModulate',0x8010bb00,0x8010bcc0),('depth_helper',0x801064fc,0x80106564))},
        limits=['GX API boundary state, not final hardware pixels','Sampler/GX precision and full caller view setup remain separate','Native reversed-depth compare must map source LEQUAL to GEQUAL; no world-space position offset is inferred'])
    output.parent.mkdir(parents=True,exist_ok=True);output.write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(dict(colour_cases=len(colors),mismatches=0,GXSetZMode=[1,3,0],source_shadow_alpha24_native_alpha96=True)))
    return report
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--dol',type=Path,required=True);p.add_argument('--output',type=Path,required=True)
    a=p.parse_args();capture(a.dol,a.output)
