#!/usr/bin/env python3
"""Whole original camera/car distance and original shadow bias scale calls."""
import argparse
import ctypes as C
import json
from pathlib import Path
import random
import struct
import subprocess
import tempfile
from vehicle_ppc_reference import OriginalPpcReference,DOL_SHA256
from vehicle_dolphin_frsqrte import DolphinFrsqrteReference
ROOT=Path(__file__).resolve().parents[1]
def bits(v):return struct.pack('>f',v)
def verify(a):
    from unicorn import ppc_const as r
    with tempfile.TemporaryDirectory()as td,DolphinFrsqrteReference(a.dolphin)as estimate:
        so=Path(td)/'bias.so'
        subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-ffp-contract=off','-shared','-fPIC','-I'+str(ROOT/'include'),
            str(ROOT/'source_bmw/mw_original_shadow_view_bias.c'),str(ROOT/'source_bmw/mw_gekko_math.c'),'-lm','-o',str(so)],check=True)
        lib=C.CDLL(str(so));lib.mw_original_shadow_view_bias.argtypes=[C.POINTER(C.c_float),C.POINTER(C.c_float),C.POINTER(C.c_float)];lib.mw_original_shadow_view_bias.restype=C.c_bool
        ref=OriginalPpcReference(a.dol.read_bytes());ref.frsqrte_reference=estimate
        ref.allowed=((0x8006098c,0x80060a18),(0x802cca84,0x802cca94));ref.write_ranges=((ref.INSTANCE,ref.INSTANCE+0x100),)
        u=ref.uc;rng=random.Random(0x802cca90);cases=[]
        points=[([0,0,v],[0,0,0])for v in(.125,.25,.5,1,4,8,100)]
        points +=[( [rng.uniform(-4000,4000)for _ in range(3)],[rng.uniform(-4000,4000)for _ in range(3)])for _ in range(512)]
        for raw_eye,raw_car in points:
            eye=(C.c_float*3)(*raw_eye);car=(C.c_float*3)(*raw_car);actual=C.c_float()
            assert lib.mw_original_shadow_view_bias(eye,car,C.byref(actual))
            u.mem_write(ref.INSTANCE,struct.pack('>3f',*eye));u.mem_write(ref.INSTANCE+0x20,struct.pack('>3f',*car))
            distance=ref._call(0x8006098c,ref.INSTANCE,r4=ref.INSTANCE+0x20,float_result=True)
            u.reg_write(r.UC_PPC_REG_FPR30,struct.unpack('>Q',struct.pack('>d',distance))[0])
            u.reg_write(r.UC_PPC_REG_FPR0,struct.unpack('>Q',struct.pack('>d',.25))[0])
            u.reg_write(r.UC_PPC_REG_10,ref.INSTANCE)
            u.emu_start(0x802cca84,0x802cca94,count=16,timeout=1000000)
            assert u.reg_read(r.UC_PPC_REG_PC)==0x802cca94
            expected=struct.unpack('>d',struct.pack('>Q',u.reg_read(r.UC_PPC_REG_FPR31)))[0]
            if bits(actual.value)!=bits(expected):raise ValueError((list(eye),list(car),distance,actual.value,expected))
            cases.append(dict(eye=list(eye),car=list(car),distance=distance,scale=expected))
        report=dict(dol_sha256=DOL_SHA256,cases=len(cases),mismatches=0,source_distance='bDistBetween8006098C..80060A18',
            source_scale='CarRenderInfo.Render802CCA84..802CCA94',source_bias_constant_address='8040AD54',source_bias=.25,
            values=cases,limits=['Exact source scalar distance and scale, not complete matrix transport or GPU pixel comparison','Native zero-distance/nonfinite guards reject without publishing; original undefined singular scale is not fabricated'])
        a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_text(json.dumps(report,indent=2)+'\n')
        print(json.dumps({k:report[k]for k in('cases','mismatches','source_bias')}))
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--dol',type=Path,required=True);p.add_argument('--dolphin',type=Path,required=True);p.add_argument('--output',type=Path,required=True)
    verify(p.parse_args())
