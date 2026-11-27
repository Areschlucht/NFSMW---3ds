#!/usr/bin/env python3
"""Native start predicate against whole original cop CheckForPursuit255C0.

Actual CanSeeTarget outcome, actor interfaces, target ctor/set/dtor and original
world clock are explicit owner boundaries. Native helper does not invent actors.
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
class Observation(C.Structure):_fields_=[(n,C.c_bool) for n in ('has_perp','actual_target_visible','has_vehicle_ai','actual_target_has_pursuit')]+[(n,C.c_float) for n in ('actual_world_seconds','actual_last_traffic_hit_seconds','actual_911_time_remaining','actual_heat','actual_speed_mps')]
class Original(OriginalContactReference):
    COP=0x60001000;TARGET=0x60002000;PERP=0x60003000
    def __init__(self,raw):
        if hashlib.sha256(raw).hexdigest()!=DOL_SHA256:raise ValueError('Unexpected executable')
        super().__init__(raw,None);self.extra_allowed=((0x800255c0,0x80025820),);self.observation=Observation();self.bound=[]
    def ret(self,value=0):self.u.reg_write(self.reg.UC_PPC_REG_3,value);self.u.reg_write(self.reg.UC_PPC_REG_PC,self.u.reg_read(self.reg.UC_PPC_REG_LR))
    def _hook(self,u,pc,size,data):
        p=self.observation;r=self.reg
        if pc==0x8019480c:
            key=u.reg_read(r.UC_PPC_REG_4)
            if key==0x80041e98:self.ret(self.PERP if p.has_perp else 0)
            elif key==0x80041e2c:self.ret(0x60004000 if p.has_vehicle_ai else 0)
            else:raise ValueError('Unexpected actual actor interface')
            return
        if pc==0x8002adf8:self.ret(u.reg_read(r.UC_PPC_REG_3));return
        if pc==0x8002ae6c:self.ret();return
        if pc==0x8002af48:
            if u.reg_read(r.UC_PPC_REG_3)==0x60005000:self.bound.append(u.reg_read(r.UC_PPC_REG_4))
            self.ret();return
        if pc==0x802782fc:self.putfloating(1,p.actual_world_seconds);self.ret();return
        if 0x6000f000<=pc<=0x6000f070 and pc%16==0:
            if pc==0x6000f000:self.ret(0x60006000)
            elif pc==0x6000f010:self.ret(0x60007000)
            elif pc==0x6000f020:self.ret(int(p.actual_target_visible))
            elif pc==0x6000f030:self.putfloating(1,p.actual_last_traffic_hit_seconds);self.ret()
            elif pc==0x6000f040:self.putfloating(1,p.actual_911_time_remaining);self.ret()
            elif pc==0x6000f050:self.ret(0x60008000 if p.actual_target_has_pursuit else 0)
            elif pc==0x6000f060:self.putfloating(1,p.actual_heat);self.ret()
            elif pc==0x6000f070:self.putfloating(1,p.actual_speed_mps);self.ret()
            return
        if pc==0x6000f080:self.ret(0x60005000);return
        super()._hook(u,pc,size,data)
    def check(self,p):
        self.observation=p;self.bound=[];u=self.u;r=self.reg;self.pair1={};self.instructions=0
        u.mem_write(self.COP,bytes(0x800));u.mem_write(self.COP+0x54,struct.pack('>I',0x6000a000));u.mem_write(self.COP+0x774,struct.pack('>I',0x6000a100))
        u.mem_write(self.TARGET+4,struct.pack('>I',0x6000a200));u.mem_write(self.PERP+4,struct.pack('>I',0x6000a300));u.mem_write(0x60004004,struct.pack('>I',0x6000a400))
        for table,off,target in ((0x6000a200,0x18,0x6000f000),(0x6000a000,0x10,0x6000f010),(0x6000a100,0x100,0x6000f020),(0x6000a300,0xb0,0x6000f030),
            (0x6000a300,0xc0,0x6000f040),(0x6000a400,0x148,0x6000f050),(0x6000a300,0x10,0x6000f060),(0x6000a200,0x128,0x6000f070),(0x6000a000,0xd0,0x6000f080)):
            u.mem_write(table+off,struct.pack('>h2xI',0,target))
        for reg,value in ((r.UC_PPC_REG_1,0x7000ff00),(r.UC_PPC_REG_3,self.COP),(r.UC_PPC_REG_4,self.TARGET),(r.UC_PPC_REG_LR,0x6000fff0)):u.reg_write(reg,value)
        u.emu_start(0x800255c0,0x6000fff0,count=20000,timeout=3000000)
        if u.reg_read(r.UC_PPC_REG_PC)!=0x6000fff0:raise ValueError('Source start budget exceeded')
        return bool(u.reg_read(r.UC_PPC_REG_3)),self.bound[:]
def verify(dol,output,cases):
    ref=Original(dol.read_bytes());rng=random.Random(0x255c0)
    with tempfile.TemporaryDirectory() as td:
        so=Path(td)/'start.so';subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-ffp-contract=off','-shared','-fPIC','-I'+str(ROOT/'include'),str(ROOT/'source_bmw/mw_pursuit_owner.c'),str(ROOT/'source_bmw/mw_gekko_math.c'),'-lm','-o',str(so)],check=True)
        lib=C.CDLL(str(so));lib.mw_pursuit_check_start.argtypes=[C.POINTER(Observation),C.POINTER(C.c_bool)];lib.mw_pursuit_check_start.restype=C.c_bool
        for i in range(cases):
            now=C.c_float(rng.uniform(100,10000)).value;last=C.c_float(now-rng.choice([0,.99,1,1.01,2])).value if i%3 else 0
            speed=C.c_float(rng.choice([0,29.05677032470703,29.056772232055664,29.056774139404297,rng.uniform(0,50)])).value
            p=Observation(bool(i&1),bool(i&2),bool(i&4),bool(i&8),now,last,rng.choice([-.1,0,.1,1]),rng.choice([1,3,3.999,4,5]),speed)
            expected,bound=ref.check(p);got=C.c_bool();assert lib.mw_pursuit_check_start(C.byref(p),C.byref(got))
            assert got.value==expected and bool(bound)==expected,(i,got.value,expected,bound)
    report={'source_dol_sha256':DOL_SHA256,'cases':cases,'mismatches':0,'whole_original_function':'AIVehicleCopCar.CheckForPursuit800255C0','limits':['Actual CanSeeTarget and source actor interfaces/target lifetime/world clock are explicit external ownership fixtures','Return admits actual target tracking; source patrol spawn and pursuit manager attachment are separate owners','No arbitrary police/chase start or proximity visibility inserted']}
    output.parent.mkdir(parents=True,exist_ok=True);output.write_text(json.dumps(report,indent=2)+'\n');return report
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--dol',type=Path,required=True);p.add_argument('--output',type=Path,required=True);p.add_argument('--cases',type=int,default=4096);a=p.parse_args();print(json.dumps(verify(a.dol,a.output,a.cases),indent=2))
