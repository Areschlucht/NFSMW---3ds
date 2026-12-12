#!/usr/bin/env python3
"""Check native scalar specialization against the captured original GX graph.

This interprets captured color/alpha selectors and regular GX integer rules.
It does NOT emulate EFB copies, texture address/filter/swap, or claim measured
original GameCube framebuffer pixels. Those inputs are explicit boundaries.
"""
import argparse
import ctypes as C
import hashlib
import json
from pathlib import Path
import random
import subprocess
import tempfile
from visual_look_reference import Constants,Looks,Look,load,ROOT

class Texels(C.Structure):
    _fields_=[('scene',C.c_ubyte*4),('intensity',C.c_ubyte*4),('black_sample',C.c_ubyte*4),('colour_sample',C.c_ubyte*4)]

def interpret(calls,k,texels):
    stages=[{}for _ in range(5)]
    for row in calls:
        name=row['name'].split('__')[0];args=row['arguments']
        if name in ('GXSetTevColorOp','GXSetTevAlphaOp','GXSetTevColorIn','GXSetTevAlphaIn','GXSetTevKColorSel','GXSetTevKAlphaSel'):
            stages[args[0]][name]=args[1:]
    regs=[[0]*4 for _ in range(4)];konst={0:list(k.glow),1:list(k.desaturation),3:list(k.tint)}
    sampled=[texels.intensity,texels.scene,texels.black_sample,texels.colour_sample,texels.scene]
    def op(inputs,settings):
        mode,bias,scale,clamp,dest=settings;assert mode==bias==0 and scale in(0,1)
        a,b,c,d=inputs;w=c+(c>>7)
        value=(((a*(256-w)+b*w)*(1<<scale)+128)>>8)+d*(1<<scale)
        assert clamp==1
        return min(255,max(0,value)),dest
    for n,s in enumerate(stages):
        old=[r[:]for r in regs];tex=sampled[n]
        def color(selector,channel):
            if selector<8:return old[selector//2][3 if selector&1 else channel]
            if selector==8:return tex[channel]
            if selector==9:return tex[3]
            if selector==12:return 255
            if selector==13:return 128
            if selector==14:return konst[s['GXSetTevKColorSel'][0]-12][channel]
            if selector==15:return 0
            raise ValueError('Unrepresented raster selector')
        def alpha(selector):
            if selector<4:return old[selector][3]
            if selector==4:return tex[3]
            if selector==6:return konst[s['GXSetTevKAlphaSel'][0]-28][3]
            if selector==7:return 0
            raise ValueError('Unrepresented alpha raster selector')
        for channel in range(3):
            value,dest=op([color(v,channel)for v in s['GXSetTevColorIn']],s['GXSetTevColorOp']);regs[dest][channel]=value
        value,dest=op([alpha(v)for v in s['GXSetTevAlphaIn']],s['GXSetTevAlphaOp']);regs[dest][3]=value
    return bytes(regs[0])

def verify(a):
    graph=json.loads(a.gx.read_text());packet=a.packet.read_bytes();assert len(graph['calls'])==47
    with tempfile.TemporaryDirectory()as tmp:
        so=Path(tmp)/'look.so';subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-pedantic','-ffp-contract=off','-shared','-fPIC','-I'+str(ROOT/'include'),str(ROOT/'source_bmw/mw_original_visual_look.c'),'-lm','-o',str(so)],check=True)
        lib=load(so);lib.mw_original_visual_combine.argtypes=[C.POINTER(Constants),C.POINTER(Texels),C.POINTER(C.c_ubyte)];lib.mw_original_visual_combine.restype=C.c_bool
        buffer=C.create_string_buffer(packet);looks=Looks();assert lib.mw_original_visual_looks_open(C.byref(looks),buffer,len(packet))
        rng=random.Random(0x8010c804);cases=0
        for i in range(looks.count):
            p=Look();k=Constants();assert lib.mw_original_visual_look_get(C.byref(looks),i,C.byref(p));assert lib.mw_original_visual_constants(C.byref(p),C.byref(k))
            inputs=[bytes([v])*16 for v in range(256)]+[bytes(rng.randrange(256)for _ in range(16))for _ in range(1024)]
            for raw in inputs:
                t=Texels.from_buffer_copy(raw);out=(C.c_ubyte*4)();assert lib.mw_original_visual_combine(C.byref(k),C.byref(t),out)
                expected=interpret(graph['calls'],k,t)
                if bytes(out)!=expected:raise ValueError(('Composite mismatch',p.name,raw.hex(),bytes(out).hex(),expected.hex()))
                cases+=1
        report=dict(gx_call_state_sha256=hashlib.sha256(a.gx.read_bytes()).hexdigest(),native_cases=cases,original_gx_stages=5,mismatches=0,
            scope='Native scalar TEV specialization vs generic interpretation of source-captured GX calls; texture sampling/copies/swaps excluded')
        a.output.write_text(json.dumps(report,indent=2)+'\n');return report

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--packet',type=Path,required=True);p.add_argument('--gx',type=Path,required=True);p.add_argument('--output',type=Path,required=True)
    print(json.dumps(verify(p.parse_args()),indent=2))
