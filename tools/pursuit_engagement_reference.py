#!/usr/bin/env python3
"""Source full roster perception/engagement window and LockInPursuitAttribs."""
import argparse
import ctypes as C
import json
from pathlib import Path
import random
import struct
import subprocess
import tempfile
from pursuit_owner_reference import Original as OwnerOriginal,State,Level,word,real
from vehicle_dolphin_frsqrte import DolphinFrsqrteReference
from vehicle_ppc_reference import DOL_SHA256
ROOT=Path(__file__).resolve().parents[1]
class Engagement(C.Structure):_fields_=[(n,C.c_uint32) for n in ('num_required_to_evade','fully_engaged_evaded','backup_trigger_count','fully_engaged','within_engagement_mask')]+[('nearest_3d',C.c_float),('nearest_2d',C.c_float)]
class Cop(C.Structure):_fields_=[(n,C.c_bool) for n in ('active','destroyed','has_pursuit_ai','support_vehicle')]+[('actual_time_since_seen',C.c_float),('actual_position',C.c_float*3)]
class Original(OwnerOriginal):
    COP=0x60010000;AI=0x60014000
    def __init__(self,raw,model):
        super().__init__(raw);self.sqrt_reference=model;self.extra_allowed+=((0x80034b18,0x80034db4),(0x8002fdd4,0x8002fe4c),(0x801933d8,0x80193458))
        self.cops=[];self.mask=0;self.level_exists=True
    def index(self,address):
        i=(address-self.COP)//64
        if not self.COP<=address<self.COP+len(self.cops)*64:raise ValueError('Unknown actual cop actor')
        return i
    def _hook(self,u,pc,size,data):
        r=self.reg
        if self.mode=='engagement':
            a=u.reg_read(r.UC_PPC_REG_3);b=u.reg_read(r.UC_PPC_REG_4)
            if pc==0x8019480c:
                i=self.index(a);self.ret(self.AI+i*32 if self.cops[i].has_pursuit_ai else 0);return
            if pc==0x6000f100:self.ret(int(self.cops[self.index(a)].active));return
            if pc==0x6000f110:self.ret(int(self.cops[self.index(a)].destroyed));return
            if pc==0x6000f120:
                i=(a-self.AI)//32;self.putfloating(1,self.cops[i].actual_time_since_seen);self.ret();return
            if pc==0x6000f130:self.ret(a+32);return
            if pc==0x6000f140:self.ret(int(self.cops[self.index(b)].support_vehicle));return
            if pc==0x6000f150:self.mask|=1<<((a-self.AI)//32);self.ret();return
        if self.mode=='lock' and pc==0x6000f160:self.ret(self.LEVEL if self.level_exists else 0);return
        super()._hook(u,pc,size,data)
    def write_engagement(self,e):
        u=self.u
        for off,value in ((0x174,e.num_required_to_evade),(0x17c,e.fully_engaged_evaded),(0x178,e.backup_trigger_count),(0x13c,e.fully_engaged)):u.mem_write(self.OWNER+off,word(value))
    def read_engagement(self):
        u=self.u
        values=[struct.unpack('>I',u.mem_read(self.OWNER+o,4))[0] for o in (0x174,0x17c,0x178,0x13c)];values.append(self.mask)
        return Engagement(*values,self.floating(26),self.floating(27))
    def observe(self,s,e,cops,target,has_level,range_,backup,dt):
        self.mode='engagement';self.cops=cops;self.mask=0;self.write(s);self.write_engagement(e);u=self.u;r=self.reg
        u.mem_write(self.OWNER+0x64,word(0x60018000)+word(len(cops))+word(len(cops)))
        for i,cop in enumerate(cops):
            address=self.COP+i*64;ai=self.AI+i*32;u.mem_write(0x60018000+i*4,word(address));u.mem_write(address,word(address)+word(0x60019000));u.mem_write(address+32,struct.pack('>3f',*cop.actual_position));u.mem_write(ai+4,word(0x6001a000))
        for table,off,target_ in ((0x60019000,0x118,0x6000f100),(0x60019000,0x100,0x6000f110),(0x6001a000,0xf0,0x6000f120),(0x60019000,0x20,0x6000f130),(self.VT,0xa0,0x6000f140),(0x6001a000,0x118,0x6000f150)):
            u.mem_write(table+off,struct.pack('>h2xI',0,target_))
        u.mem_write(self.OWNER+0x50,word(self.VT));u.mem_write(self.OWNER+0x9c,word(0x60009000));u.mem_write(0x6000900c,struct.pack('>3f',*target))
        u.mem_write(self.LEVEL+8,word(self.LAYOUT));u.mem_write(self.LAYOUT+0x98,real(range_));u.mem_write(self.LAYOUT+0xa0,real(backup))
        for reg,value in ((r.UC_PPC_REG_28,self.OWNER),(r.UC_PPC_REG_23,self.OWNER+0x4c),(r.UC_PPC_REG_24,self.LEVEL if has_level else 0),(r.UC_PPC_REG_CR,(1<<14) if has_level else (1<<13))):u.reg_write(reg,value)
        self.putfloating(29,dt);self.call(0x80034b18,0x80034db4);return self.read(),self.read_engagement()
    def lock(self,s,e,level):
        self.mode='lock';self.level_exists=True;self.write(s);self.write_engagement(e);u=self.u;r=self.reg
        u.mem_write(self.OWNER+0x50,word(self.VT));u.mem_write(self.VT+0x288,struct.pack('>h2xI',0,0x6000f160));u.mem_write(self.LEVEL+8,word(self.LAYOUT))
        u.mem_write(self.LAYOUT+0x70,word(level.num_required_to_evade));u.mem_write(self.LAYOUT+0x9c,word(level.backup_trigger_count));u.mem_write(self.LAYOUT+0x90,real(level.cooldown_required))
        u.reg_write(r.UC_PPC_REG_3,self.OWNER);self.call(0x8002fdd4,0x6000fff0)
        result=Engagement.from_buffer_copy(bytes(e))
        for field,off in (('num_required_to_evade',0x174),('fully_engaged_evaded',0x17c),('backup_trigger_count',0x178)):setattr(result,field,struct.unpack('>I',u.mem_read(self.OWNER+off,4))[0])
        return self.read(),result
def verify(dol,dolphin,output,cases):
    rng=random.Random(0x34b18)
    with DolphinFrsqrteReference(dolphin) as model,tempfile.TemporaryDirectory() as td:
        ref=Original(dol.read_bytes(),model);so=Path(td)/'engagement.so';subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-ffp-contract=off','-shared','-fPIC','-I'+str(ROOT/'include'),str(ROOT/'source_bmw/mw_pursuit_owner.c'),str(ROOT/'source_bmw/mw_gekko_math.c'),'-lm','-o',str(so)],check=True)
        lib=C.CDLL(str(so));lib.mw_pursuit_owner_observe_cops.argtypes=[C.POINTER(State),C.POINTER(Engagement),C.POINTER(Cop),C.c_size_t,C.POINTER(C.c_float),C.c_bool,C.c_float,C.c_float,C.c_float];lib.mw_pursuit_owner_observe_cops.restype=C.c_bool
        lib.mw_pursuit_owner_lock_level.argtypes=[C.POINTER(State),C.POINTER(Engagement),C.POINTER(Level)];lib.mw_pursuit_owner_lock_level.restype=C.c_bool
        for i in range(cases):
            s=State();s.time_since_seen=rng.uniform(-5,100);s.status=i%5;s.cooldown_required=60;s.backup_timer=rng.uniform(-1,40)
            e=Engagement(rng.randrange(33),rng.randrange(33),rng.randrange(10),0,0,0,0);count=i%7;target=(C.c_float*3)(*[rng.uniform(-1000,1000) for _ in range(3)]);cops=(Cop*count)()
            for j in range(count):
                cops[j]=Cop(bool(rng.randrange(2)),bool(rng.randrange(2)),bool(rng.randrange(2)),bool(rng.randrange(2)),rng.uniform(-.25,100),(C.c_float*3)(target[0]+rng.uniform(-300,300),target[1]+rng.choice([-1.51,-1.5,-1.49,0,1.49,1.5,1.51]),target[2]+rng.uniform(-300,300)))
            has_level=True;range_=rng.choice([50,150,300]);backup=rng.choice([15,30,45]);dt=C.c_float(rng.choice([1/60,.1,1])).value
            expected,expected_e=ref.observe(s,e,cops,target,has_level,range_,backup,dt);actual=State.from_buffer_copy(bytes(s));actual_e=Engagement.from_buffer_copy(bytes(e))
            assert lib.mw_pursuit_owner_observe_cops(C.byref(actual),C.byref(actual_e),cops,count,target,has_level,range_,backup,dt)
            assert bytes(actual)==bytes(expected) and bytes(actual_e)==bytes(expected_e),(i,'roster',bytes(actual).hex(),bytes(expected).hex(),bytes(actual_e).hex(),bytes(expected_e).hex())
            level=Level();level.key=1;level.cooldown_required=rng.choice([20,60,120]);level.num_required_to_evade=rng.randrange(1,10);level.backup_trigger_count=rng.randrange(10)
            expected,expected_e=ref.lock(s,e,level);actual=State.from_buffer_copy(bytes(s));actual_e=Engagement.from_buffer_copy(bytes(e))
            assert lib.mw_pursuit_owner_lock_level(C.byref(actual),C.byref(actual_e),C.byref(level)) and bytes(actual)==bytes(expected) and bytes(actual_e)==bytes(expected_e),(i,'lock')
    report={'source_dol_sha256':DOL_SHA256,'cases_per_consumer':cases,'mismatches':0,'whole_original_function':'AIPursuit.LockInPursuitAttribs8002FDD4','source_roster_window':'80034B18..80034DB4',
        'limits':['Actual complete roster, actor active/destroyed/support state, source sight ages/positions and original source level are explicit required interfaces','No actors, support vehicles, sightings or evaded-cop counts are invented','Source vector/sqrt helpers execute unchanged with checksum-pinned offline Dolphin frsqrte reference']}
    output.parent.mkdir(parents=True,exist_ok=True);output.write_text(json.dumps(report,indent=2)+'\n');return report
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for n in ('dol','dolphin','output'):p.add_argument('--'+n,type=Path,required=True)
    p.add_argument('--cases',type=int,default=4096);a=p.parse_args();print(json.dumps(verify(a.dol,a.dolphin,a.output,a.cases),indent=2))
