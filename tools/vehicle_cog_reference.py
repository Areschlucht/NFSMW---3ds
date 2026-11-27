#!/usr/bin/env python3
"""Independent unchanged Chassis::SetCOG call comparison for normal task input.

Only four real virtual interface boundaries are supplied: owner->rigid body,
physical body dimensions, previous wheel contact count and the CG setter. The
original complete 372-byte function, including its float FMA and airborne branch,
executes without arithmetic instruction patches. No executable bytes exported.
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

from map_recovery_contact_reference import OriginalContactReference
from vehicle_ppc_reference import DOL_SHA256

ROOT=Path(__file__).resolve().parents[1]
class Input(C.Structure):
    _fields_=[(n,C.c_float) for n in ('front_axle','wheel_base','front_weight_bias','roll_center_inches','front_ride_inches','rear_ride_inches','ride_adjustment_inches','body_half_height')]+[('contact_count',C.c_uint32)]

def bits(v):return struct.pack('>f',v)

class OriginalCogReference(OriginalContactReference):
    OWNER=0x60001000
    def __init__(self,raw):
        if hashlib.sha256(raw).hexdigest()!=DOL_SHA256:raise ValueError('Unexpected executable')
        super().__init__(raw,None)
        self.extra_allowed=((0x80244e18,0x80244f8c),)
        self.setter=None;self.contacts=0;self.dimensions=(1,1,1)
    def _hook(self,u,pc,size,data):
        r=self.reg
        if pc in (0x6000f000,0x6000f010,0x6000f020,0x6000f030):
            if pc==0x6000f000:
                if u.reg_read(r.UC_PPC_REG_3)!=0x60002000:raise ValueError('Unexpected GetRigidBody owner')
                u.reg_write(r.UC_PPC_REG_3,0x60003000)
            elif pc==0x6000f010:
                if u.reg_read(r.UC_PPC_REG_4)!=0x60003000:raise ValueError('Unexpected GetDimension owner')
                u.mem_write(u.reg_read(r.UC_PPC_REG_3),struct.pack('>3f',*self.dimensions))
            elif pc==0x6000f020:
                if u.reg_read(r.UC_PPC_REG_3)!=self.OWNER+0x50:raise ValueError('Unexpected contact owner')
                u.reg_write(r.UC_PPC_REG_3,self.contacts)
            else:
                if u.reg_read(r.UC_PPC_REG_3)!=0x60003000:raise ValueError('Unexpected SetCG owner')
                if self.setter is not None:raise ValueError('Duplicate SetCG')
                self.setter=bytes(u.mem_read(u.reg_read(r.UC_PPC_REG_4),12))
            u.reg_write(r.UC_PPC_REG_PC,u.reg_read(r.UC_PPC_REG_LR));return
        return super()._hook(u,pc,size,data)
    def apply(self,x):
        r=self.reg;u=self.u;self.setter=None;self.contacts=x.contact_count;self.dimensions=(1,x.body_half_height,2)
        self.pair1={};self.instructions=0
        owner=bytearray(0x100)
        for off,val in ((0x38,0x60002000),(0x54,0x60006000),(0x58,0x60003000),(0x7c,0x60007000)):struct.pack_into('>I',owner,off,val)
        u.mem_write(self.OWNER,bytes(owner))
        u.mem_write(0x60002000,struct.pack('>II',0,0x60004000))
        u.mem_write(0x60003000,struct.pack('>II',0,0x60005000))
        for table,off,pc in ((0x60004000,0xa8,0x6000f000),(0x60005000,0xa0,0x6000f010),(0x60006000,0xa0,0x6000f020),(0x60005000,0x78,0x6000f030)):
            u.mem_write(table+off,struct.pack('>h2xI',0,pc))
        layout=bytearray(0x80)
        for off,val in ((0x54,x.wheel_base),(0x64,x.front_axle),(0x6c,x.front_weight_bias),(0x50,x.roll_center_inches),(0x18,x.front_ride_inches),(0x1c,x.rear_ride_inches)):
            struct.pack_into('>f',layout,off,val)
        u.mem_write(0x60007000,bytes(layout))
        u.mem_write(0x7000f000,bytes(4096));u.reg_write(r.UC_PPC_REG_1,0x7000ff00);u.reg_write(r.UC_PPC_REG_3,self.OWNER);u.reg_write(r.UC_PPC_REG_LR,0x6000fff0)
        self.putfloating(1,0);self.putfloating(2,x.ride_adjustment_inches)
        u.emu_start(0x80244e18,0x6000fff0,count=3000,timeout=200000)
        if u.reg_read(r.UC_PPC_REG_PC)!=0x6000fff0 or self.setter is None:raise ValueError('SetCOG reference did not complete')
        return self.setter

def verify(dol,output,cases=4096):
    raw=dol.read_bytes();ref=OriginalCogReference(raw);rng=random.Random(0x244e18)
    # Link only the section under comparison. Unrelated source producers may
    # still be in progress; gc-sections discards their unresolved code paths.
    with tempfile.TemporaryDirectory(prefix='mw-cog-reference-') as tmp:
        library=Path(tmp)/'cog.so'
        exports=Path(tmp)/'exports.map';exports.write_text('MW_COG_TEST { global: mw_vehicle_source_cog; local: *; };\n')
        subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-fno-fast-math','-ffp-contract=off','-ffunction-sections','-fdata-sections','-shared','-fPIC','-I'+str(ROOT/'include'),str(ROOT/'source_bmw/mw_vehicle_source.c'),str(ROOT/'source_bmw/mw_gekko_math.c'),str(ROOT/'source_bmw/mw_physics_tires.c'),'-Wl,--gc-sections','-Wl,--version-script='+str(exports),'-lm','-o',str(library)],check=True)
        lib=C.CDLL(str(library));fn=lib.mw_vehicle_source_cog;fn.argtypes=[C.POINTER(Input),C.POINTER(C.c_float)];fn.restype=C.c_bool
        counts={str(i):0 for i in range(5)}
        for i in range(cases):
            x=Input(front_axle=rng.uniform(.1,2),wheel_base=rng.uniform(1.8,4),front_weight_bias=rng.uniform(20,80),roll_center_inches=rng.uniform(-8,12),front_ride_inches=rng.uniform(0,10),rear_ride_inches=rng.uniform(0,10),ride_adjustment_inches=rng.uniform(-2,4),body_half_height=rng.uniform(.3,1.3),contact_count=i%5)
            if i%7==0:x.front_ride_inches=x.rear_ride_inches
            expected=ref.apply(x);actual=(C.c_float*3)();assert fn(C.byref(x),actual)
            got=b''.join(bits(v) for v in actual)
            if got!=expected:raise AssertionError((i,got.hex(),expected.hex(),{k:getattr(x,k) for k,_ in Input._fields_}))
            counts[str(x.contact_count)]+=1
    report={'source_dol_sha256':DOL_SHA256,'original_function':'80244E18..80244F8C','original_complete_calls':cases,'previous_contact_counts':counts,'float_bit_mismatches':0,'dispatch':'Original task SetCOG(0,Tunings.Value[3]) after SimStart before ComputeState','limitations':['Original four virtual getter/setter boundaries supplied explicit physical values; not a whole vehicle trajectory','The arbitrary first SetCOG parameter is fixed zero because that is the actual normal SuspensionRacer task call','Physical body-dimension, contact-count and tuning producers remain separately source-bound; no visual-bounds substitute']}
    output.parent.mkdir(parents=True,exist_ok=True);output.write_text(json.dumps(report,indent=2)+'\n');return report

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--dol',type=Path,required=True);p.add_argument('--output',type=Path,required=True);p.add_argument('--cases',type=int,default=4096);a=p.parse_args();print(json.dumps(verify(a.dol,a.output,a.cases),indent=2))
