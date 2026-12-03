#!/usr/bin/env python3
"""Compare shaper light color arithmetic with original elSetupLights fragments."""
import argparse
import ctypes as C
import json
from pathlib import Path
import random
import struct
import subprocess
import tempfile
from vehicle_ppc_reference import OriginalPpcReference,DOL_SHA256

ROOT=Path(__file__).resolve().parents[1]
class Light(C.Structure):
    _fields_=[('mode',C.c_uint32),('theta',C.c_float),('phi',C.c_float),('rgb',C.c_float*3),('scale',C.c_float)]
class Rig(C.Structure):
    _fields_=[('address',C.c_uint32),('name',C.c_char_p),('lights',Light*4),('position',C.c_float*4),('override',C.c_uint32)]


def verify(dol,manifest,output):
    from unicorn import ppc_const as r
    rows=json.loads(manifest.read_text())['rows'];ref=OriginalPpcReference(dol.read_bytes())
    ref.allowed=((0x800f9d10,0x800f9d64),(0x800f9dd4,0x800f9e04))
    rng=random.Random(0x800f9d10);cases=0
    with tempfile.TemporaryDirectory() as td:
        so=Path(td)/'light.so'
        subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-pedantic','-ffp-contract=off','-shared','-fPIC','-I'+str(ROOT/'include'),str(ROOT/'source_bmw/mw_original_car_lights.c'),'-lm','-o',str(so)],check=True)
        lib=C.CDLL(str(so));lib.mw_original_car_light_colours.argtypes=[C.POINTER(Rig),C.POINTER(C.c_float)];lib.mw_original_car_light_colours.restype=C.c_bool
        for row in rows:
            for case in range(32):
                value=Rig()
                for i,l in enumerate(row['lights']):
                    value.lights[i].rgb[:]=l['rgb'];value.lights[i].scale=l['scale']
                    if case:
                        value.lights[i].rgb[:]=[rng.uniform(-1,4)for _ in range(3)]
                        value.lights[i].scale=rng.uniform(-1,4)
                native=(C.c_float*12)();assert lib.mw_original_car_light_colours(C.byref(value),native)
                source=bytearray(136)
                for i,l in enumerate(value.lights):struct.pack_into('>I6f',source,4+i*28,l.mode,l.theta,l.phi,*l.rgb,l.scale)
                u=ref.uc;u.mem_write(ref.INSTANCE,bytes(source));u.mem_write(ref.STACK-0x100,bytes(0x1000))
                u.reg_write(r.UC_PPC_REG_1,ref.STACK);u.reg_write(r.UC_PPC_REG_MSR,0x2000)
                for reg,v in ((r.UC_PPC_REG_14,ref.STACK+0x2ac),(r.UC_PPC_REG_15,ref.INSTANCE+0x14),(r.UC_PPC_REG_16,ref.STACK+0x2b0),(r.UC_PPC_REG_17,ref.INSTANCE+0x18),(r.UC_PPC_REG_18,ref.STACK+0x2b4)):
                    u.reg_write(reg,v)
                u.mem_write(ref.STACK+0x4c0,struct.pack('>I',ref.INSTANCE+0x1c))
                u.mem_write(ref.STACK+0x4bc,struct.pack('>I',ref.INSTANCE+0x10))
                u.mem_write(ref.STACK+0x4c4,struct.pack('>I',ref.STACK+0x2a8))
                u.reg_write(r.UC_PPC_REG_FPR26,0)
                u.reg_write(r.UC_PPC_REG_FPR29,struct.unpack('>Q',struct.pack('>d',255.))[0])
                for i in range(3):
                    u.reg_write(r.UC_PPC_REG_29,(i+1)*28);u.reg_write(r.UC_PPC_REG_25,i+1)
                    u.emu_start(0x800f9d10,0x800f9d64,count=100,timeout=1000000)
                    assert u.reg_read(r.UC_PPC_REG_PC)==0x800f9d64
                    base=ref.STACK+8+i*16
                    u.reg_write(r.UC_PPC_REG_9,base);u.reg_write(r.UC_PPC_REG_30,base)
                    u.reg_write(r.UC_PPC_REG_29,3)
                    u.reg_write(r.UC_PPC_REG_FPR31,struct.unpack('>Q',struct.pack('>d',0.003921568859368563))[0])
                    u.emu_start(0x800f9dd4,0x800f9e04,count=100,timeout=1000000)
                    assert u.reg_read(r.UC_PPC_REG_PC)==0x800f9e04
                expected=bytes(u.mem_read(ref.STACK+0x2a8,48));actual=struct.pack('>12f',*native)
                if actual!=expected:raise ValueError(('Color mismatch',row['name'],case,actual.hex(),expected.hex()))
                cases+=1
    result=dict(dol_sha256=DOL_SHA256,cases=cases,mismatches=0,
        original_ranges=['elSetupLights800F9D10..64','elSetupLights800F9DD4..9E04'],
        boundary='Source three color rows only, not active rig selection, direction projection, ambient or final material color')
    output.write_text(json.dumps(result,indent=2)+'\n');return result


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--dol',type=Path,required=True);p.add_argument('--manifest',type=Path,required=True);p.add_argument('--output',type=Path,required=True)
    a=p.parse_args();print(json.dumps(verify(a.dol,a.manifest,a.output),indent=2))
