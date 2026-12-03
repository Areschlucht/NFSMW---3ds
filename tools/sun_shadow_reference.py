#!/usr/bin/env python3
"""Compare authored sun shadow direction with bounded original instructions."""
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
class Sun(C.Structure):
    _fields_=[('data',C.c_void_p),('bytes',C.c_size_t),('count',C.c_uint32)]
class Profile(C.Structure):
    _fields_=[('key',C.c_uint32),('name',C.c_char_p),('position',C.c_float*3),('shadow_position',C.c_float*3)]

def verify(a):
    from unicorn.ppc_const import UC_PPC_REG_1,UC_PPC_REG_25,UC_PPC_REG_MSR,UC_PPC_REG_PC
    raw=a.packet.read_bytes()
    with tempfile.TemporaryDirectory() as td,DolphinFrsqrteReference(a.dolphin) as estimate:
        so=Path(td)/'sun.so'
        subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-pedantic','-ffp-contract=off','-shared','-fPIC',
            '-I'+str(ROOT/'include'),str(ROOT/'source_bmw/mw_original_sun.c'),str(ROOT/'source_bmw/mw_gekko_math.c'),'-lm','-o',str(so)],check=True)
        lib=C.CDLL(str(so));lib.mw_original_sun_open.argtypes=[C.POINTER(Sun),C.c_void_p,C.c_size_t];lib.mw_original_sun_open.restype=C.c_bool
        lib.mw_original_sun_get.argtypes=[C.POINTER(Sun),C.c_uint32,C.POINTER(Profile)];lib.mw_original_sun_get.restype=C.c_bool
        lib.mw_original_sun_shadow_direction.argtypes=[C.POINTER(Profile),C.POINTER(C.c_float),C.POINTER(C.c_float)];lib.mw_original_sun_shadow_direction.restype=C.c_bool
        packet=C.create_string_buffer(raw);sun=Sun();assert lib.mw_original_sun_open(C.byref(sun),packet,len(raw))
        ref=OriginalPpcReference(a.dol.read_bytes());ref.frsqrte_reference=estimate
        ref.allowed=((0x802d0014,0x802d0078),(0x80041b14,0x80041b34),(0x80060ac0,0x80060b8c))
        ref.write_ranges=((ref.INSTANCE,ref.INSTANCE+16),)
        rng=random.Random(0x802d0074);cases=0;zero=0;profiles=[]
        for i in range(sun.count):
            p=Profile();assert lib.mw_original_sun_get(C.byref(sun),i,C.byref(p));profiles.append(p.name.decode())
            positions=[list(p.shadow_position),[0,0,0],[737.40375,2388.2534,177.28937]]
            positions += [[rng.uniform(-8000,8000),rng.uniform(-8000,8000),rng.uniform(-200,500)]for _ in range(125)]
            for position in positions:
                car=(C.c_float*3)(*position);out=(C.c_float*3)();assert lib.mw_original_sun_shadow_direction(C.byref(p),car,out)
                u=ref.uc;u.mem_write(ref.INSTANCE,struct.pack('>3f',*car));u.mem_write(ref.STACK-0x100,bytes(0x200))
                u.mem_write(ref.STACK+0x48,struct.pack('>3f',*p.shadow_position))
                u.reg_write(UC_PPC_REG_1,ref.STACK);u.reg_write(UC_PPC_REG_25,ref.INSTANCE);u.reg_write(UC_PPC_REG_MSR,0x2000)
                u.emu_start(0x802d0014,0x802d0078,count=1000,timeout=1000000)
                if u.reg_read(UC_PPC_REG_PC)!=0x802d0078:raise ValueError('Original shadow direction budget exceeded')
                expected=bytes(u.mem_read(ref.STACK+0x38,12))
                actual=struct.pack('>3f',*out)
                if actual!=expected:raise ValueError(('Direction mismatch',p.name,list(car),actual.hex(),expected.hex()))
                cases+=1;zero+=list(car)==list(p.shadow_position)
        report=dict(dol_sha256=DOL_SHA256,profiles=profiles,cases=cases,zero_length_cases=zero,mismatches=0,
            original_ranges=['DrawAmbientShadow802D0014..0074','bVector3 copy80041B14..30','bNormalize80060AC0..B88'],
            scope='Source light-minus-car direction only; no shadow geometry, tilt, clipping or draw parity')
        a.output.write_text(json.dumps(report,indent=2)+'\n');return report

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--dol',type=Path,required=True);p.add_argument('--packet',type=Path,required=True)
    p.add_argument('--dolphin',type=Path,required=True);p.add_argument('--output',type=Path,required=True)
    print(json.dumps(verify(p.parse_args()),indent=2))
