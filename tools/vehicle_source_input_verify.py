#!/usr/bin/env python3
"""Compare source auto reverse/coast braking against unchanged PowerPC."""
import argparse
import ctypes as C
import hashlib
import json
from pathlib import Path
import random
import struct
import subprocess
import tempfile
from vehicle_contact_frame_reference import OriginalWheelFrameReference
from vehicle_ppc_reference import DOL_SHA256
from vehicle_attributes import VehicleAttributes
from vehicle_verify_original import ATTR_SHA
from unicorn.ppc_const import *
ROOT=Path(__file__).resolve().parents[1]

class Reference(OriginalWheelFrameReference):
    def __init__(self,raw):
        if hashlib.sha256(raw).hexdigest()!=DOL_SHA256:raise ValueError('Unknown original executable')
        super().__init__(raw,None)
        self.extra_allowed+=((0x80243998,0x80243b4c),(0x8024364c,0x802437fc))
        u=self.u;obj=bytearray(0x350)
        struct.pack_into('>I',obj,0x88,0x60002000);struct.pack_into('>I',obj,0x50,0x60006000)
        u.mem_write(0x60001000,bytes(obj))
        u.mem_write(0x60002000,struct.pack('>II',0x60002000,0x60003000))
        u.mem_write(0x60004000,struct.pack('>II',0,0x60005000))
        for table,offset,callback in [(0x60003000,0x128,0),(0x60005000,0x10,1),(0x60005000,0x20,2),(0x60006000,0x38,3),(0x60006000,0x40,4)]:
            u.mem_write(table+offset,struct.pack('>II',0,0x6000f000+callback*0x10))
    def _hook(self,u,pc,size,data):
        if pc==0x8019480c:u.reg_write(UC_PPC_REG_3,0x60004000)
        elif pc==0x6000f000:self.putfloating(1,self.speed)
        elif pc==0x6000f010:u.reg_write(UC_PPC_REG_3,self.gear)
        elif pc==0x6000f020:
            self.request=u.reg_read(UC_PPC_REG_4)
            if self.accept:self.gear=self.request
        elif pc==0x6000f030:self.gas=self.floating(1)
        elif pc==0x6000f040:self.brake=self.floating(1)
        else:return super()._hook(u,pc,size,data)
        u.reg_write(UC_PPC_REG_PC,u.reg_read(UC_PPC_REG_LR))
    def controls(self,speed,gas,brake,gear,accept=True):
        self.speed=speed;self.gas=gas;self.brake=brake;self.gear=gear;self.request=None;self.accept=accept
        for routine in (0x80243998,0x8024364c):
            self.putfloating(1,gas);self.putfloating(2,brake)
            self.run(routine,0x6000fff0,[(UC_PPC_REG_3,0x60001000)])
        return self.request,self.gear,self.gas,self.brake

class SpeedReference(OriginalWheelFrameReference):
    def __init__(self,raw):
        super().__init__(raw,None)
        self.extra_allowed+=((0x80224ff0,0x80225194),(0x80224268,0x8022432c),(0x80058124,0x8005812c))
    def _hook(self,u,pc,size,data):
        if pc==0x801e9c48:
            u.reg_write(UC_PPC_REG_3,0x6000e000);u.reg_write(UC_PPC_REG_PC,u.reg_read(UC_PPC_REG_LR));return
        return super()._hook(u,pc,size,data)
    def speedometer(self,trans,engine,tires,gear,rpm):
        args=[]
        for n,data in enumerate((trans,engine,tires)):
            wrapper=0x60001000+n*0x1000;layout=wrapper+0x100
            self.u.mem_write(wrapper+8,struct.pack('>I',layout));self.u.mem_write(layout,data);args.append(wrapper)
        self.putfloating(1,rpm)
        self.run(0x80224ff0,0x6000fff0,[(UC_PPC_REG_3,args[0]),(UC_PPC_REG_4,args[1]),(UC_PPC_REG_5,args[2]),(UC_PPC_REG_6,gear),(UC_PPC_REG_7,0)])
        return self.floating(1)

def verify(dol,cases=4096,attributes=None):
    ref=Reference(dol.read_bytes());rng=random.Random(43998)
    with tempfile.TemporaryDirectory(prefix='mw-source-input-') as tmp:
        so=Path(tmp)/'source.so'
        subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-fno-fast-math','-ffp-contract=off','-shared','-fPIC','-ffunction-sections','-I'+str(ROOT/'include'),str(ROOT/'source_bmw/mw_vehicle_source.c'),str(ROOT/'source_bmw/mw_physics_transmission.c'),str(ROOT/'source_bmw/mw_physics_engine.c'),str(ROOT/'source_bmw/mw_gekko_math.c'),str(ROOT/'source_bmw/mw_physics_tires.c'),'-lm','-o',str(so)],check=True)
        lib=C.CDLL(str(so));request=lib.mw_vehicle_source_reverse_request;request.argtypes=[C.c_float,C.c_float,C.c_float,C.c_uint,C.POINTER(C.c_uint)];request.restype=C.c_bool
        controls=lib.mw_vehicle_source_controls;controls.argtypes=[C.c_float]*4+[C.c_uint,C.POINTER(C.c_float),C.POINTER(C.c_float)];controls.restype=C.c_bool
        for i in range(cases):
            speed=C.c_float(rng.choice([-5,-4.999,0,2.499,2.5,8,10,rng.uniform(-20,30)])).value
            gas=C.c_float(rng.choice([0,.2,1])).value;brake=C.c_float(rng.choice([0,.2,1])).value;gear=rng.randrange(8);accept=bool(rng.randrange(2))
            original=ref.controls(speed,gas,brake,gear,accept)
            out=C.c_uint();got_request=out.value if request(speed,gas,brake,gear,C.byref(out)) else None
            if got_request is not None:got_request=out.value
            assert got_request==original[0],(i,speed,gas,brake,gear,original,got_request)
            resulting=got_request if got_request is not None and accept else gear
            g=C.c_float();b=C.c_float();assert controls(speed,gas,brake,0,resulting,C.byref(g),C.byref(b))
            assert resulting==original[1] and struct.pack('>2f',g.value,b.value)==struct.pack('>2f',*original[2:]),(i,speed,gas,brake,gear,original,g.value,b.value)
        speed_cases=0
        if attributes:
            raw=attributes.read_bytes()
            if hashlib.sha256(raw).hexdigest()!=ATTR_SHA:raise ValueError('Unknown attributes revision')
            db=VehicleAttributes(raw);speed_ref=SpeedReference(dol.read_bytes())
            fn=lib.mw_vehicle_source_speedometer;fn.argtypes=[C.POINTER(C.c_float)]+[C.c_float]*5;fn.restype=C.c_float
            def layout(row):return bytes(db.bin[row['layout']:row['layout']+db.classes[row['class_key']]['base_size']])
            for name in ('bmwm3gtre46','m3gtre46careerstart'):
                er=db.find('engine',name);tr=db.find('transmission',name);ti=db.find('tires',name);ef=db.fields(er);tf=db.fields(tr);tif=db.fields(ti)
                dims=(C.c_float*6)(*[v for n in ('SECTION_WIDTH','ASPECT_RATIO','RIM_SIZE') for v in tif[n]['value']])
                for gear,ratio in enumerate(tf['GEAR_RATIO']['value']['values']):
                    for rpm in (ef['IDLE']['value'],ef['RED_LINE']['value'],3500.,9000.):
                        expected=speed_ref.speedometer(layout(tr),layout(er),layout(ti),gear,rpm)
                        got=fn(dims,ratio,tf['FINAL_GEAR']['value'],ef['IDLE']['value'],ef['RED_LINE']['value'],rpm)
                        assert struct.pack('>f',got)==struct.pack('>f',expected),(name,gear,rpm,got,expected)
                        speed_cases+=1
    return dict(dol_sha256=DOL_SHA256,cases=cases,speedometer_cases=speed_cases,original_ranges=['80243998..80243B4C','8024364C..802437FC','80224FF0..80225194'],comparison='Exact float bits; accepted and rejected external gear requests',limitations=['Input deadzone/event dispatch and handbrake final SetBrake override are outside these two original routines'])

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--dol',type=Path,required=True);p.add_argument('--output',type=Path,required=True);p.add_argument('--cases',type=int,default=4096)
    p.add_argument('--attributes',type=Path)
    a=p.parse_args();report=verify(a.dol,a.cases,a.attributes);a.output.write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
