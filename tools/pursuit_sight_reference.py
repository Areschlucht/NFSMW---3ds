#!/usr/bin/env python3
"""Unchanged original cop CanSeeTarget and visibility sample clock comparison.

World LOS is an explicit actual-hit boundary fixture. This verifies original
range/cone/hiding/refresh state; it never supplies a guessed clear world ray.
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
from vehicle_dolphin_frsqrte import DolphinFrsqrteReference
ROOT=Path(__file__).resolve().parents[1]
class State(C.Structure):_fields_=[('refresh_timer',C.c_float),('time_since_seen',C.c_float),('cone_cosine',C.c_float),('hidden_latch',C.c_bool)]
class Observation(C.Structure):_fields_=[(n,C.c_bool) for n in ('target_exists','target_active','has_perp','hidden_from_cars','attached_pursuit','has_level','pursuit_meter_can_show_busted')]+[(n,C.c_float) for n in ('source_vision_near','source_vision_far')]+[(n,C.c_float*3) for n in ('actual_cop_position','actual_cop_forward','actual_target_position')]
RAY=C.CFUNCTYPE(C.c_bool,C.c_void_p,C.POINTER(C.c_float),C.POINTER(C.c_float),C.c_uint,C.POINTER(C.c_bool))
def word(v):return struct.pack('>I',v)
def real(v):return struct.pack('>f',v)
def f32(v):return C.c_float(v).value
class Original(OriginalContactReference):
    COP=0x60001000;TARGET=0x60002000;PERP=0x60003000;PURSUIT=0x60004000;BODY=0x60005000;VEHICLE=0x60006000;LEVEL=0x60007000
    def __init__(self,raw,model):
        if hashlib.sha256(raw).hexdigest()!=DOL_SHA256:raise ValueError('Unexpected executable')
        super().__init__(raw,model);self.extra_allowed=((0x8002501c,0x80025484),(0x80028114,0x800281d8),(0x801933d8,0x80193498),(0x80193088,0x801930a8),(0x801931c0,0x801931dc))
        self.observation=Observation();self.hit=False;self.rays=[]
    def ret(self,value=0):self.u.reg_write(self.reg.UC_PPC_REG_3,value);self.u.reg_write(self.reg.UC_PPC_REG_PC,self.u.reg_read(self.reg.UC_PPC_REG_LR))
    def _hook(self,u,pc,size,data):
        r=self.reg;p=self.observation
        if pc==0x8019480c:self.ret(self.PERP if p.has_perp else 0);return
        if pc==0x6000f000:self.ret(int(p.hidden_from_cars));return
        if pc==0x6000f010:self.ret(self.PURSUIT if p.attached_pursuit else 0);return
        if pc==0x6000f020:self.ret(self.LEVEL if p.has_level else 0);return
        if pc==0x6000f030:self.ret(self.BODY);return
        if pc==0x6000f040:
            target=u.reg_read(r.UC_PPC_REG_4);u.mem_write(target,struct.pack('>3f',*p.actual_cop_forward));self.ret();return
        if pc==0x6000f050:self.ret(0x60009000);return
        if pc==0x6000f060:self.ret(int(p.pursuit_meter_can_show_busted));return
        if pc==0x6000f070:self.ret(self.TARGET);return
        if pc==0x80314950:
            target=u.reg_read(r.UC_PPC_REG_3);n=u.reg_read(r.UC_PPC_REG_5);u.mem_write(target,bytes(n));self.ret(target);return
        if pc==0x802f11bc:
            endpoints=u.reg_read(r.UC_PPC_REG_4);mode=u.reg_read(r.UC_PPC_REG_6);self.rays.append((bytes(u.mem_read(endpoints,32)),mode));self.ret(int(self.hit));return
        super()._hook(u,pc,size,data)
    def setup(self,state,observation,hit):
        self.observation=observation;self.hit=hit;self.rays=[];u=self.u;p=observation
        u.mem_write(self.COP,bytes(0x800));u.mem_write(self.COP+0x7c4,real(state.time_since_seen)+real(state.refresh_timer));u.mem_write(self.COP+0x7d0,real(state.cone_cosine)+word(int(state.hidden_latch)))
        u.mem_write(self.COP+0x54,word(0x6000a000));u.mem_write(self.COP+0x38,word(self.VEHICLE));u.mem_write(self.COP+0x774,word(0x6000a400));u.mem_write(self.COP+0x778,word(int(p.target_exists)))
        u.mem_write(self.TARGET+0x18,word(0x6000b000 if p.has_perp else 0));u.mem_write(self.TARGET+0xc,struct.pack('>3f',*p.actual_target_position));u.mem_write(self.TARGET+0x28,word(int(p.target_active)))
        for ptr,table in ((self.PERP,0x6000a100),(self.PURSUIT,0x6000a200),(self.VEHICLE,0x6000a300),(self.BODY,0x6000a500)):
            u.mem_write(ptr+4,word(table))
        for table,off,adjust,target in ((0x6000a100,0x60,0,0x6000f000),(0x6000a000,0x148,0,0x6000f010),(0x6000a100,0x28,0,0x6000f020),(0x6000a300,0xa8,0,0x6000f030),
            (0x6000a500,0x70,0,0x6000f040),(0x6000a500,0x48,0,0x6000f050),(0x6000a200,0xd0,0,0x6000f060),(0x6000a000,0xd0,0,0x6000f070),(0x6000a400,0x100,-0x770,0x8002501c)):
            u.mem_write(table+off,struct.pack('>h2xI',adjust,target))
        u.mem_write(self.LEVEL+8,word(0x6000c000));u.mem_write(0x6000c0b0,real(p.source_vision_far));u.mem_write(0x6000c0b8,real(p.source_vision_near));u.mem_write(0x60009000,struct.pack('>3f',*p.actual_cop_position))
    def call(self,pc,stop):
        u=self.u;r=self.reg;self.instructions=0;self.pair1={};u.mem_write(0x7000f000,bytes(4096))
        for reg,value in ((r.UC_PPC_REG_1,0x7000ff00),(r.UC_PPC_REG_3,self.COP),(r.UC_PPC_REG_4,self.TARGET),(r.UC_PPC_REG_31,self.COP),(r.UC_PPC_REG_LR,0x6000fff0)):u.reg_write(reg,value)
        u.emu_start(pc,stop,count=20000,timeout=3000000)
        if u.reg_read(r.UC_PPC_REG_PC)!=stop:raise ValueError('Source sight budget exceeded at '+hex(u.reg_read(r.UC_PPC_REG_PC)))
    def read(self):
        u=self.u;age,timer=struct.unpack('>2f',u.mem_read(self.COP+0x7c4,8));cos,latch=struct.unpack('>fI',u.mem_read(self.COP+0x7d0,8));return State(timer,age,cos,bool(latch))
    def can_see(self,state,p,hit):
        self.setup(state,p,hit);self.call(0x8002501c,0x6000fff0);return self.read(),bool(self.u.reg_read(self.reg.UC_PPC_REG_3)),self.rays[:]
    def step(self,state,p,dt,hit):
        self.setup(state,p,hit);self.putfloating(31,dt);self.call(0x80028114,0x800281d8);return self.read(),self.rays[:]
def verify(dol,dolphin,output,cases):
    rng=random.Random(0x2501c)
    with DolphinFrsqrteReference(dolphin) as model,tempfile.TemporaryDirectory() as td:
        ref=Original(dol.read_bytes(),model);so=Path(td)/'sight.so';subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-ffp-contract=off','-shared','-fPIC','-I'+str(ROOT/'include'),str(ROOT/'source_bmw/mw_pursuit_owner.c'),str(ROOT/'source_bmw/mw_gekko_math.c'),'-lm','-o',str(so)],check=True)
        lib=C.CDLL(str(so));lib.mw_pursuit_sight_can_see.argtypes=[C.POINTER(State),C.POINTER(Observation),RAY,C.c_void_p,C.POINTER(C.c_bool)];lib.mw_pursuit_sight_can_see.restype=C.c_bool
        lib.mw_pursuit_sight_step.argtypes=[C.POINTER(State),C.POINTER(Observation),C.c_float,RAY,C.c_void_p];lib.mw_pursuit_sight_step.restype=C.c_bool
        for i in range(cases):
            state=State(rng.choice([0,.24,.25,.26,.5]),rng.uniform(-.25,100),-.30000001192092896,bool(i&1));cop=[f32(rng.uniform(-5000,5000)) for _ in range(3)];target=[f32(cop[j]+rng.uniform(-200,200)) for j in range(3)]
            if i%7==0:target=[f32(cop[0]),f32(cop[1]),f32(cop[2]+rng.choice([0,49.99,50,149.99,150,151]))]
            p=Observation(True,True,bool(i&2),bool(i&4),bool(i&8),bool(i&16),bool(i&32),rng.choice([10,50]),rng.choice([-1,150,151,201]),(C.c_float*3)(*cop),(C.c_float*3)(0,0,1),(C.c_float*3)(*target));hit=bool(i&64);rays=[]
            @RAY
            def native_ray(ctx,begin,end,mode,result):
                rays.append((struct.pack('>8f',*begin[:4],*end[:4]),mode));result[0]=hit;return True
            expected,visible,expected_rays=ref.can_see(state,p,hit);actual=State.from_buffer_copy(bytes(state));result=C.c_bool()
            assert lib.mw_pursuit_sight_can_see(C.byref(actual),C.byref(p),native_ray,None,C.byref(result))
            assert bytes(actual)==bytes(expected) and result.value==visible and rays==expected_rays,(i,'CanSeeTarget',visible,result.value,rays,expected_rays)
            p.target_exists=bool(i%5);p.target_active=bool(i%3);dt=f32(rng.choice([1/60,.1,.25,1]));expected,expected_rays=ref.step(state,p,dt,hit);rays.clear();actual=State.from_buffer_copy(bytes(state))
            assert lib.mw_pursuit_sight_step(C.byref(actual),C.byref(p),dt,native_ray,None)
            assert bytes(actual)==bytes(expected) and rays==expected_rays,(i,'refresh',bytes(actual).hex(),bytes(expected).hex(),rays,expected_rays)
    report={'source_dol_sha256':DOL_SHA256,'cases_per_consumer':cases,'mismatches':0,'whole_original_function':'AIVehicleCopCar.CanSeeTarget8002501C','source_sample_window':'AIVehiclePursuit.Update80028114..800281D8',
        'limits':['Original world CheckHitWorld is a supplied actual-hit boundary fixture, not recovered by this comparison','Actual source sqrt/rsqrt/vector helpers execute unchanged with checksum-pinned external Dolphin frsqrte model','Not console perception/hardware trace; no clear LOS or damage invented']}
    output.parent.mkdir(parents=True,exist_ok=True);output.write_text(json.dumps(report,indent=2)+'\n');return report
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for name in ('dol','dolphin','output'):p.add_argument('--'+name,type=Path,required=True)
    p.add_argument('--cases',type=int,default=4096);a=p.parse_args();print(json.dumps(verify(a.dol,a.dolphin,a.output,a.cases),indent=2))
