#!/usr/bin/env python3
"""Compare native upgrade normalization/endpoints/field interpolation to DOL.

Attribute element lookup is an explicit supplied-data boundary. The original
BlendParts arithmetic and scalar/direct access branches execute unchanged.
This does not run the mutable Attrib collection graph or install car parts.
"""
import argparse
import ctypes as C
import json
import random
import struct
import subprocess
import tempfile
from pathlib import Path
from map_recovery_contact_reference import OriginalContactReference

ROOT=Path(__file__).resolve().parents[1]
class Plan(C.Structure):
    _fields_=[('action',C.c_int),('level',C.c_int32),('lower',C.c_uint32),('upper',C.c_uint32),('fraction',C.c_float),('upper_direct',C.c_bool)]
class Reference(OriginalContactReference):
    def __init__(self,raw):
        super().__init__(raw,None)
        self.extra_allowed=((0x802219a0,0x80221b14),(0x80229fe8,0x8022a288),
                            (0x80223648,0x80223698),(0x8022314c,0x80223160),
                            (0x80222be0,0x80222bf8))
        self.elements={}
    def _hook(self,u,pc,size,user):
        if pc==0x80058708:
            key=(u.reg_read(self.reg.UC_PPC_REG_3),u.reg_read(self.reg.UC_PPC_REG_4))
            if key not in self.elements:raise ValueError(('Unexpected attribute fixture',key))
            u.reg_write(self.reg.UC_PPC_REG_3,self.elements[key]);u.reg_write(self.reg.UC_PPC_REG_PC,u.reg_read(self.reg.UC_PPC_REG_LR));return
        return super()._hook(u,pc,size,user)
    def reset(self):
        self.instructions=0;self.pair1={};self.u.reg_write(self.reg.UC_PPC_REG_1,0x7000f000)
    def fragment(self,start,end):
        self.u.emu_start(start,end,count=10000,timeout=1000000)
        if self.u.reg_read(self.reg.UC_PPC_REG_PC)!=end:raise ValueError('Upgrade original fragment budget')
    def normalize(self,level,maximum):
        self.reset();self.u.reg_write(self.reg.UC_PPC_REG_30,level);self.u.reg_write(self.reg.UC_PPC_REG_3,maximum)
        self.fragment(0x80223648,0x80223698);return C.c_float(self.floating(1)).value
    def endpoints(self,count):
        self.reset();u=self.u;r=self.reg;u.reg_write(r.UC_PPC_REG_3,count);u.reg_write(r.UC_PPC_REG_30,0)
        self.fragment(0x8022314c,0x80223160);return u.reg_read(r.UC_PPC_REG_30),u.reg_read(r.UC_PPC_REG_29)
    def preset(self,level,maximum):
        self.reset();u=self.u;r=self.reg;u.mem_write(0x7000f030,struct.pack('>i',level));u.reg_write(r.UC_PPC_REG_27,maximum)
        self.fragment(0x80222be0,0x80222bf8);return C.c_int32(u.reg_read(r.UC_PPC_REG_3)).value
    def blend(self,kind,low,high,t,index,direct):
        self.reset();self.elements={};u=self.u;r=self.reg
        for i,value in enumerate((low,high,None)):
            address=0x60001000+i*0x100;data=0x60002000+i*0x100
            present=i==2 or value is not None
            u.mem_write(address,bytes(16));u.mem_write(data,bytes(8))
            if i<2 and present:u.mem_write(data,struct.pack('>i' if kind==1 else '>2f' if kind==2 else '>f',*value))
            if direct and index==0 and present:u.mem_write(address+12,struct.pack('>I',data))
            else:self.elements[address,index]=data if present else 0
        for n,v in [(3,0x60001000),(4,0x60001100),(5,index),(6,0x60001200)]:u.reg_write(r.UC_PPC_REG_0+n,v)
        self.putfloating(1,t);u.reg_write(r.UC_PPC_REG_LR,0x6000fff0)
        start=(0x80229fe8,0x8022a110,0x802219a0)[kind]
        self.fragment(start,0x6000fff0)
        return bytes(u.mem_read(0x60002200,8 if kind==2 else 4))

def verify(a):
    ref=Reference(a.dol.read_bytes());rng=random.Random(0x80221e54);errors=[];field_cases=0;plan_cases=0
    with tempfile.TemporaryDirectory() as td:
        so=Path(td)/'upgrade.so'
        subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-ffp-contract=off','-shared','-fPIC',
                        '-I'+str(ROOT/'include'),str(ROOT/'source_bmw/mw_upgrade_blend.c'),'-lm','-o',str(so)],check=True)
        lib=C.CDLL(str(so));lib.mw_upgrade_plan.argtypes=[C.c_int32,C.c_int32,C.c_int32,C.c_uint32,C.POINTER(Plan)];lib.mw_upgrade_plan.restype=C.c_bool
        lib.mw_upgrade_preset_plan.argtypes=lib.mw_upgrade_plan.argtypes;lib.mw_upgrade_preset_plan.restype=C.c_bool
        for case in range(a.cases):
            maximum=rng.randrange(1,9);level=rng.randrange(1,maximum+1);references=rng.choice([2,3,4,8]);p=Plan()
            assert lib.mw_upgrade_plan(0,level,maximum,references,C.byref(p))
            expected=ref.normalize(level,maximum);indices=ref.endpoints(references)
            if struct.pack('>f',p.fraction)!=struct.pack('>f',expected) or (p.lower,p.upper)!=indices or p.upper_direct!=(expected>=1):errors.append(dict(case=case,stage='plan'))
            preset=rng.randrange(-2,12);assert lib.mw_upgrade_preset_plan(0,preset,maximum,references,C.byref(p))
            if p.level!=ref.preset(preset,maximum):errors.append(dict(case=case,stage='preset'))
            plan_cases+=1
            for kind in range(3):
                t=C.c_float(rng.uniform(-.1,1.1) if case%4 else rng.choice([0,.25,.5,.75,1])).value
                if kind==1:
                    low=[rng.randrange(-1000000,1000000)];high=[rng.randrange(-1000000,1000000)];ctype=C.c_int32;fmt='>i'
                else:
                    low=[C.c_float(rng.uniform(-10000,10000)).value for _ in range(2 if kind==2 else 1)]
                    high=[C.c_float(rng.uniform(-10000,10000)).value for _ in range(len(low))];ctype=C.c_float;fmt='>2f' if kind==2 else '>f'
                if case%11==0:low=None
                if case%13==0:high=None
                l=None if low is None else (ctype*len(low))(*low);h=None if high is None else (ctype*len(high))(*high)
                out=(ctype*(2 if kind==2 else 1))();fn=getattr(lib,('mw_upgrade_blend_float','mw_upgrade_blend_int','mw_upgrade_blend_axles')[kind])
                fn.argtypes=[C.c_void_p,C.c_void_p,C.c_float,C.c_void_p];fn.restype=C.c_bool
                assert fn(l,h,t,out)
                expected=ref.blend(kind,low,high,t,case%3,bool(case%2));actual=struct.pack(fmt,*out)
                if actual!=expected:errors.append(dict(case=case,stage='field',kind=kind,actual=actual.hex(),expected=expected.hex()))
                field_cases+=1
    return dict(plan_cases=plan_cases,field_cases=field_cases,mismatches=len(errors),first=errors[:4],
                scope='Unchanged normalization, endpoint and preset clamp fragments plus complete float/int/AxlePair BlendParts bodies; supplied Attrib element lookup boundary; no collection graph/install claim')
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--dol',type=Path,required=True);p.add_argument('--output',type=Path,required=True);p.add_argument('--cases',type=int,default=1024)
    a=p.parse_args();report=verify(a);a.output.write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
    if report['mismatches']:raise SystemExit(1)
