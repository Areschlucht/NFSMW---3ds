#!/usr/bin/env python3
"""Unchanged-original lap knockout selection and racer/timer stop comparison.

Roster/parameter/time/actor/event interfaces are supplied explicit boundaries;
no game code or private asset bytes are exported.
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
class Timer(C.Structure):
    _fields_=[('start_time',C.c_float),('total_time',C.c_float),('running',C.c_uint32)]
class Racer(C.Structure):
    _fields_=[('completed_laps',C.c_int32),('knocked_out',C.c_bool),('finished_racing',C.c_bool),('timers',Timer*3)]
class Input(C.Structure):
    _fields_=[('original_type',C.c_int32),('opponents',C.c_int32),('knockouts_per_lap',C.c_int32),('finished_lap',C.c_int32),('racers',C.POINTER(Racer)),('racer_count',C.c_size_t),('roster_admitted',C.c_bool)]
class Plan(C.Structure):
    _fields_=[('threshold',C.c_int32),('completed_count',C.c_uint32),('count',C.c_uint32),('racer_indices',C.c_uint32*16)]

class Original(OriginalContactReference):
    OWNER=0x60001000;STATUS=0x60002000;PARAMS=0x60007000;RACERS=0x60010000
    def __init__(self,raw):
        if hashlib.sha256(raw).hexdigest()!=DOL_SHA256:raise ValueError('Wrong executable')
        super().__init__(raw,None)
        self.extra_allowed=((0x801c376c,0x801c3924),(0x801a2498,0x801a24f8),(0x801b3570,0x801b35a8),(0x801b35dc,0x801b362c))
        self.mode='plan';self.selected=[];self.events=[];self.times=[0,0,0];self.recalculate=0
    def _hook(self,u,pc,size,data):
        r=self.reg
        if pc==0x801c3874:
            self.counted=u.reg_read(r.UC_PPC_REG_28)
            self.threshold=C.c_int32(u.reg_read(r.UC_PPC_REG_30)).value
        boundaries=(0x801c3e74,0x8019ea10,0x801a1940,0x801a32b4,0x8019def4,
            0x801a7320,0x801a5e0c,0x801a7df8,0x8019eba8,0x80194960,
            0x801c2f38,0x801eb8d0,0x801d9f4c,0x802782fc)
        if pc in boundaries:
            a,b,c=(u.reg_read(r.UC_PPC_REG_3+i) for i in range(3))
            value=None
            if pc==0x801c3e74:value=1
            elif pc==0x8019ea10:
                if b>=self.input.racer_count:raise ValueError('Invalid original roster access')
                value=self.RACERS+b*0x1a8
            elif pc==0x801a1940:pass # Actual external lap-stat storage, not selection.
            elif pc==0x801a32b4:
                if a!=self.RACERS or b!=((self.input.finished_lap+1)&0xffffffff):raise ValueError('Wrong StartLap owner/order')
                u.mem_write(a+0x3c,struct.pack('>i',self.input.finished_lap))
            elif pc==0x8019def4:self.recalculate+=1
            elif pc==0x801a7320:value=self.input.original_type&0xffffffff
            elif pc==0x801a5e0c:value=self.input.knockouts_per_lap&0xffffffff
            elif pc==0x801a7df8:value=self.input.opponents&0xffffffff
            elif pc==0x8019eba8:value=self.input.racer_count
            elif pc==0x80194960:
                index=c-0x1000
                if index>=self.input.racer_count:raise ValueError('Wrong original simable handle')
                u.mem_write(0x60008004,struct.pack('>I',0x60009000+index*16));value=0x60008000
            elif pc==0x801c2f38:
                index=(a-0x60009000)//16
                if a!=0x60009000+index*16 or index>=self.input.racer_count:raise ValueError('Wrong knockout actor')
                self.selected.append(index)
            elif pc==0x801eb8d0:
                if a!=12:raise ValueError('Wrong knockout event size')
                value=0x6000a000
            elif pc==0x801d9f4c:self.events.append((b-self.RACERS)//0x1a8)
            else:
                owner=u.reg_read(r.UC_PPC_REG_31)
                index=(owner-self.OWNER-0x160)//12
                if not 0<=index<3:raise ValueError('Wrong timer clock getter')
                self.putfloating(1,self.times[index])
            if value is not None:u.reg_write(r.UC_PPC_REG_3,value)
            u.reg_write(r.UC_PPC_REG_PC,u.reg_read(r.UC_PPC_REG_LR));return
        super()._hook(u,pc,size,data)
    def call(self,entry,owner,r4=0):
        u=self.u;r=self.reg;self.pair1={};self.instructions=0
        u.mem_write(0x7000f000,bytes(4096));u.reg_write(r.UC_PPC_REG_1,0x7000ff00)
        u.reg_write(r.UC_PPC_REG_3,owner);u.reg_write(r.UC_PPC_REG_4,r4&0xffffffff)
        u.reg_write(r.UC_PPC_REG_LR,0x6000fff0)
        u.emu_start(entry,0x6000fff0,count=20000,timeout=300000)
        if u.reg_read(r.UC_PPC_REG_PC)!=0x6000fff0:raise ValueError('Original budget exhausted')
    def plan(self,x):
        self.input=x;self.selected=[];self.events=[];self.recalculate=0
        self.counted=0;self.threshold=0
        u=self.u;u.mem_write(0x8041d30c,struct.pack('>I',self.STATUS))
        u.mem_write(self.STATUS+0x1aac,struct.pack('>I',self.PARAMS))
        for i in range(x.racer_count):
            racer=bytearray(0x1a8);state=x.racers[i]
            struct.pack_into('>I',racer,0,0x1000+i)
            struct.pack_into('>I',racer,0x1c,int(state.knocked_out))
            struct.pack_into('>i',racer,0x3c,state.completed_laps)
            u.mem_write(self.RACERS+i*0x1a8,bytes(racer))
        self.call(0x801c376c,0x60009000,x.finished_lap)
        if self.selected!=self.events:raise ValueError('Knockout/event order mismatch')
        return self.selected
    def apply(self,x,times):
        self.times=times;self.recalculate=0;u=self.u
        racer=bytearray(0x1a8)
        struct.pack_into('>I',racer,0x1c,int(x.knocked_out));struct.pack_into('>I',racer,0x30,int(x.finished_racing))
        for i,t in enumerate(x.timers):struct.pack_into('>ffI',racer,0x160+i*12,t.start_time,t.total_time,t.running)
        u.mem_write(self.OWNER,bytes(racer));self.call(0x801a2498,self.OWNER)
        out=Racer.from_buffer_copy(bytes(x));raw=bytes(u.mem_read(self.OWNER,0x1a8))
        out.knocked_out=bool(struct.unpack_from('>I',raw,0x1c)[0])
        for i in range(3):out.timers[i]=Timer(*struct.unpack_from('>ffI',raw,0x160+i*12))
        return out,bool(self.recalculate)

def verify(dol,output,cases):
    ref=Original(dol.read_bytes());rng=random.Random(0x1c376c);selected=0;threshold_cases=0
    with tempfile.TemporaryDirectory() as td:
        so=Path(td)/'knockout.so'
        subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-ffp-contract=off','-shared','-fPIC','-I'+str(ROOT/'include'),str(ROOT/'source_bmw/mw_race_knockout.c'),'-lm','-o',str(so)],check=True)
        lib=C.CDLL(str(so));lib.mw_race_knockout_plan.argtypes=[C.POINTER(Input),C.POINTER(Plan)];lib.mw_race_knockout_plan.restype=C.c_bool
        lib.mw_race_knockout_apply.argtypes=[C.POINTER(Racer),C.POINTER(C.c_float),C.POINTER(C.c_bool)];lib.mw_race_knockout_apply.restype=C.c_bool
        for i in range(cases):
            n=rng.randint(2,8);racers=(Racer*n)();lap=rng.randint(1,7)
            for j in range(n):
                racers[j].completed_laps=lap if j==0 else rng.randint(0,lap+1)
                racers[j].knocked_out=j!=0 and rng.choice([False,False,True])
            x=Input(3 if i%7 else rng.choice([-1,0,1,2,4,5]),n-1,rng.choice([0,1,1,2,3]),lap,racers,n,True)
            expected=ref.plan(x);plan=Plan();assert lib.mw_race_knockout_plan(C.byref(x),C.byref(plan))
            actual=list(plan.racer_indices[:plan.count])
            assert actual==expected,(i,actual,expected)
            assert plan.threshold==ref.threshold and plan.completed_count==ref.counted,(i,plan.threshold,ref.threshold,plan.completed_count,ref.counted)
            selected+=len(actual);threshold_cases+=bool(actual)
            state=Racer(completed_laps=lap,knocked_out=i%3==0,finished_racing=i%5==0)
            times=[]
            for j in range(3):
                state.timers[j]=Timer(rng.uniform(-100,100),rng.uniform(0,1000),rng.choice([0,1,4,0xffffffff]));times.append(C.c_float(rng.uniform(-10,10000)).value)
            expected,ranks=ref.apply(state,times);got=C.c_bool(False)
            assert lib.mw_race_knockout_apply(C.byref(state),(C.c_float*3)(*times),C.byref(got))
            assert bytes(state)==bytes(expected) and got.value==ranks,(i,bytes(state).hex(),bytes(expected).hex())
    report={'source_dol_sha256':DOL_SHA256,'unchanged_Game_NotifyLapFinished_calls':cases,
        'unchanged_GRacerInfo_KnockOut_calls':cases,'unchanged_timer_Stop_GetTime_consumers':True,
        'knockout_requests':selected,'lap_notifications_with_knockouts':threshold_cases,'mismatches':0,
        'limits':['Authoritative lap/roster/parameter/rank-update/actor resolution/event interfaces are explicit boundaries',
        'Full Game_KnockoutRacer owner notifications/controller effects remain separate',
        'No native race-type3 app activation or opponent AI is claimed']}
    output.parent.mkdir(parents=True,exist_ok=True);output.write_text(json.dumps(report,indent=2)+'\n');return report
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--dol',type=Path,required=True);p.add_argument('--output',type=Path,required=True);p.add_argument('--cases',type=int,default=4096)
    a=p.parse_args();print(json.dumps(verify(a.dol,a.output,a.cases),indent=2))
