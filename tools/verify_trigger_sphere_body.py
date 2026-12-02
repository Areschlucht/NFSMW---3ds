#!/usr/bin/env python3
"""Compare sphere-body acceptance with unchanged WTriggerManager.CheckCollideRB."""
import argparse,ctypes as C,json,random,struct,subprocess,tempfile
from pathlib import Path
from map_recovery_contact_reference import OriginalContactReference
from vehicle_dolphin_frsqrte import DolphinFrsqrteReference
ROOT=Path(__file__).resolve().parents[1]
class Observation(C.Structure):
    _fields_=[('center',C.c_float*3),('radius',C.c_float),('position',C.c_float*3),
              ('velocity',C.c_float*3),('body_radius',C.c_float),('speed',C.c_float),('seconds',C.c_float)]
class Ref(OriginalContactReference):
    def __init__(self,*args):
        super().__init__(*args)
        self.extra_allowed=((0x8030654c,0x8030672c),(0x803068e8,0x80306914),
                            (0x80267078,0x80267088),(0x802670a8,0x80267108),
                            (0x801931c0,0x801931f0),(0x801930e8,0x80193110),
                            (0x80193364,0x8019338c),(0x801933b4,0x80193458))
    def run(self,p,shape=2,height=0):
        u=self.u;r=self.reg;self.instructions=0;self.pair1={}
        body,table,holder,state,trigger=0x60001000,0x60002000,0x60003000,0x60004000,0x60005000
        u.mem_write(body,bytes(0x100));u.mem_write(table,bytes(0x100));u.mem_write(state,bytes(0x100));u.mem_write(trigger,bytes(0x80))
        u.mem_write(body+4,struct.pack('>I',table));u.mem_write(body+0x88,struct.pack('>I',holder));u.mem_write(holder,struct.pack('>I',state))
        for offset,address in [(0x30,0x80267078),(0x60,0x802670d8),(0x50,0x802670b8),(0x48,0x802670a8)]:u.mem_write(table+offset,struct.pack('>h2xI',0,address))
        u.mem_write(state+0x10,struct.pack('>3f',*p.position));u.mem_write(state+0x20,struct.pack('>3f',*p.velocity));u.mem_write(state+0x6c,struct.pack('>f',p.body_radius))
        u.mem_write(trigger+0x10,bytes([shape]));u.mem_write(trigger+0x14,struct.pack('>f',height));u.mem_write(trigger+0x30,struct.pack('>4f',*p.center,p.radius))
        for n,value in [(1,0x7000f000),(3,0),(4,body),(5,trigger)]:u.reg_write(r.UC_PPC_REG_0+n,value)
        self.putfloating(1,p.seconds);u.reg_write(r.UC_PPC_REG_LR,0x6000fff0)
        u.emu_start(0x8030654c,0x6000fff0,count=20000,timeout=1000000)
        if u.reg_read(r.UC_PPC_REG_PC)!=0x6000fff0:raise ValueError('Original trigger budget')
        return bool(u.reg_read(r.UC_PPC_REG_3))
def verify(a):
    with tempfile.TemporaryDirectory() as td,DolphinFrsqrteReference(a.dolphin) as estimate:
        so=Path(td)/'sphere.so'
        subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-ffp-contract=off','-shared','-fPIC','-Iinclude','source_bmw/mw_trigger_sphere.c','source_bmw/mw_gekko_math.c','-lm','-o',str(so)],cwd=ROOT,check=True)
        lib=C.CDLL(str(so));lib.mw_trigger_sphere_body.argtypes=[C.POINTER(Observation),C.POINTER(C.c_bool)];lib.mw_trigger_sphere_body.restype=C.c_bool
        lib.mw_trigger_cylinder_body.argtypes=[C.POINTER(Observation),C.c_float,C.POINTER(C.c_bool)];lib.mw_trigger_cylinder_body.restype=C.c_bool
        ref=Ref(a.dol.read_bytes(),estimate);rng=random.Random(0x30654c);errors=[];hits=0
        # Source speed is computed by the same independently recovered sqrt
        # stages as actual RigidBody.GetSpeed. Keep it explicit in runtime API.
        for case in range(a.cases):
            p=Observation();p.center[:]=[rng.uniform(-5000,5000),rng.uniform(-100,300),rng.uniform(-5000,5000)];p.radius=rng.uniform(1,20);p.body_radius=rng.uniform(.5,4);p.seconds=rng.choice([0,1/60,1/30,.1]);p.velocity[:]=[rng.uniform(-80,80)for _ in range(3)]
            # Getter output is captured from the unchanged original below.
            p.position[:]=[p.center[i]+rng.uniform(-30,30)for i in range(3)]
            if case%8 in (0,1,2):
                p.center[:]=[0,0,0];p.radius=7;p.body_radius=2;p.seconds=0;p.velocity[:]=[0,0,0]
                p.position[:]=[C.c_float(9+(-1,0,1)[case%8]*.000001).value,0,0]
            elif case%8==3:
                p.center[:]=[4257.524,78.698,9.291];p.position[:]=[4264.68,78.698,9.291]
                p.radius=7;p.body_radius=2.27;p.velocity[:]=[0,0,0];p.seconds=0
            ref.run(p)
            # Read source GetSpeed return before the original caller consumes
            # it via a dedicated getter invocation using the established state.
            ref.instructions=0;ref.pair1={};u=ref.u;r=ref.reg;u.reg_write(r.UC_PPC_REG_3,0x60001000);u.reg_write(r.UC_PPC_REG_1,0x7000f000);u.reg_write(r.UC_PPC_REG_LR,0x6000fff0);u.emu_start(0x802670d8,0x6000fff0,count=2000);p.speed=ref.floating(1)
            native_speed=C.c_float();lib.mw_trigger_body_speed.argtypes=[C.POINTER(C.c_float),C.POINTER(C.c_float)];lib.mw_trigger_body_speed.restype=C.c_bool
            assert lib.mw_trigger_body_speed(p.velocity,C.byref(native_speed))
            if struct.pack('>f',native_speed.value)!=struct.pack('>f',p.speed):errors.append(dict(case=case,stage='speed',actual=native_speed.value,expected=p.speed))
            height=C.c_float(p.radius*4).value;expected=ref.run(p,a.shape,height);actual=C.c_bool()
            if a.shape==2:assert lib.mw_trigger_sphere_body(C.byref(p),C.byref(actual))
            else:assert lib.mw_trigger_cylinder_body(C.byref(p),height,C.byref(actual))
            hits+=actual.value
            if actual.value!=expected:errors.append(dict(case=case,actual=actual.value,expected=expected))
        return dict(cases=a.cases,shape=a.shape,hits=hits,mismatches=len(errors),first=errors[:4],scope='Unchanged original full CheckCollideRB nondirectional path with actual RigidBody radius/speed/position/velocity getter calls; type2sphere or type3radius-trigger')
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for name in ('dol','dolphin','output'):p.add_argument('--'+name,type=Path,required=True)
    p.add_argument('--shape',type=int,choices=(2,3),default=3)
    p.add_argument('--cases',type=int,default=1024);a=p.parse_args();report=verify(a);a.output.write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
    if report['mismatches']:raise SystemExit(1)
