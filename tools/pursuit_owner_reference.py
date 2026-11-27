#!/usr/bin/env python3
"""Compare source pursuit cooldown/reacquisition task tail and terminal owner."""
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
class State(C.Structure):
    _fields_=[(n,C.c_float) for n in ('time_since_seen','hidden_time','mode_timer','cooldown_required','cooldown_remaining','evade_level','pursuit_meter','spawn_timer','backup_timer')]+[('last_known_position',C.c_float*3),('status',C.c_uint32)]+[(n,C.c_bool) for n in ('cooldown_displayed','force_heli_search','perp_in_sight','busted','bailed')]
class Tail(C.Structure):
    _fields_=[(n,C.c_bool) for n in ('has_level','has_perp','hidden_from_cars','hidden_from_helicopters','is_player','has_player_hud')]+[(n,C.c_float) for n in ('hidden_multiplier','spawn_interval','inner_distance','middle_distance','outer_distance','actual_nearest_3d','actual_bust_speed_mps','actual_target_speed_mps')]+[('actual_target_position',C.c_float*3)]
class Commands(C.Structure):_fields_=[(n,C.c_bool) for n in ('cooldown_started','report_cooldown_infraction','notify_player_evaded')]
F32={n:o for n,o in zip(('time_since_seen','hidden_time','mode_timer','cooldown_required','cooldown_remaining','evade_level','pursuit_meter','spawn_timer','backup_timer'),(0x158,0x154,0x160,0x134,0x130,0x12c,0x140,0xf4,0x220))}
FLAGS={'cooldown_displayed':0x15c,'force_heli_search':0xfc,'perp_in_sight':0x144,'busted':0x114,'bailed':0x118}
def f32(x):return C.c_float(x).value
def word(x):return struct.pack('>I',x)
def real(x):return struct.pack('>f',x)
class Original(OriginalContactReference):
    OWNER=0x60001000;LEVEL=0x60002000;PERP=0x60003000;VT=0x60004000;LAYOUT=0x60005000
    def __init__(self,raw):
        if hashlib.sha256(raw).hexdigest()!=DOL_SHA256:raise ValueError('Unexpected executable')
        super().__init__(raw,None);self.extra_allowed=((0x8003556c,0x80035aa4),(0x8003434c,0x80034378),(0x80035b6c,0x80035c04))
        self.commands=Commands();self.params=Tail();self.required=60;self.ready=False
    def ret(self,value=0):
        self.u.reg_write(self.reg.UC_PPC_REG_3,value);self.u.reg_write(self.reg.UC_PPC_REG_PC,self.u.reg_read(self.reg.UC_PPC_REG_LR))
    def _hook(self,u,pc,size,data):
        r=self.reg
        if pc==0x6000f000:self.ret(int(self.params.hidden_from_cars));return
        if pc==0x6000f010:self.ret(int(self.params.hidden_from_helicopters));return
        if pc==0x6000f020:self.ret(int(self.params.is_player));return
        if pc==0x6000f030:self.putfloating(1,f32(self.required-7));self.ret();return
        if pc==0x6000f040:self.commands.notify_player_evaded=True;self.ret();return
        if pc==0x6000f050:self.ret(int(self.ready));return
        if pc==0x80057250:
            key=u.reg_read(r.UC_PPC_REG_4);values={0x7fcee250:self.params.hidden_multiplier,0x8ce3219f:self.params.inner_distance,0xeda0e29c:self.params.middle_distance}
            if key not in values:raise ValueError('Unknown source pursuit attribute '+hex(key))
            u.mem_write(0x60008000,real(values[key]));self.ret(0x60008000);return
        if pc==0x8002b1b0:self.putfloating(1,self.params.actual_target_speed_mps);self.ret();return
        if pc==0x801b45c8:self.commands.report_cooldown_infraction=True;self.ret();return
        super()._hook(u,pc,size,data)
    def call(self,pc,stop):
        u=self.u;r=self.reg;self.pair1={};self.instructions=0
        u.mem_write(0x7000f000,bytes(4096));u.reg_write(r.UC_PPC_REG_1,0x7000ff00);u.reg_write(r.UC_PPC_REG_LR,0x6000fff0)
        u.emu_start(pc,stop,count=10000,timeout=3000000)
        if u.reg_read(r.UC_PPC_REG_PC)!=stop:raise ValueError('Source pursuit owner budget exceeded at '+hex(u.reg_read(r.UC_PPC_REG_PC))+' after '+str(self.instructions)+' instructions')
    def write(self,s):
        u=self.u;u.mem_write(self.OWNER,bytes(0x300))
        for n,o in F32.items():u.mem_write(self.OWNER+o,real(getattr(s,n)))
        for n,o in FLAGS.items():u.mem_write(self.OWNER+o,word(int(getattr(s,n))))
        u.mem_write(self.OWNER+0x148,struct.pack('>3f',*s.last_known_position));u.mem_write(self.OWNER+0x21c,word(s.status))
    def read(self):
        s=State();u=self.u
        for n,o in F32.items():setattr(s,n,struct.unpack('>f',u.mem_read(self.OWNER+o,4))[0])
        for n,o in FLAGS.items():setattr(s,n,bool(struct.unpack('>I',u.mem_read(self.OWNER+o,4))[0]))
        s.last_known_position[:]=struct.unpack('>3f',u.mem_read(self.OWNER+0x148,12));s.status=struct.unpack('>I',u.mem_read(self.OWNER+0x21c,4))[0];return s
    def finish(self,s,p,dt):
        self.params=p;self.required=s.cooldown_required;self.commands=Commands();self.write(s);u=self.u;r=self.reg
        u.mem_write(self.OWNER+0x50,word(self.VT));u.mem_write(self.OWNER+0x9c,word(0x60009000));u.mem_write(0x6000900c,struct.pack('>3f',*p.actual_target_position))
        u.mem_write(self.LEVEL+8,word(self.LAYOUT));u.mem_write(self.LAYOUT+0x80,real(p.spawn_interval));u.mem_write(self.LAYOUT+0xb0,real(p.outer_distance))
        u.mem_write(self.PERP+4,word(0x60006000));u.mem_write(0x8041ef88,word(0x60007000 if p.has_player_hud else 0));u.mem_write(0x60007004,word(0x60007100))
        for table,off,target in ((0x60006000,0x60,0x6000f000),(0x60006000,0x68,0x6000f010),(self.VT,0x120,0x6000f020),(self.VT,0x50,0x6000f030),(0x60007100,0x60,0x6000f040)):
            u.mem_write(table+off,struct.pack('>h2xI',0,target))
        for register,value in ((r.UC_PPC_REG_28,self.OWNER),(r.UC_PPC_REG_23,self.OWNER+0x4c),(r.UC_PPC_REG_24,self.LEVEL if p.has_level else 0),(r.UC_PPC_REG_25,self.PERP if p.has_perp else 0)):
            u.reg_write(register,value)
        u.reg_write(r.UC_PPC_REG_CR,(1<<14) if p.has_level else (1<<13));self.putfloating(29,dt);self.putfloating(26,p.actual_nearest_3d);self.putfloating(25,p.actual_bust_speed_mps)
        self.call(0x8003556c,0x80035aa4);result=self.read();self.commands.cooldown_started=not s.cooldown_displayed and result.cooldown_displayed
        return result,self.commands
    def busted_timer(self,timer,increment):
        self.u.mem_write(self.OWNER+0x108,real(timer)+real(increment));self.u.reg_write(self.reg.UC_PPC_REG_28,self.OWNER)
        self.call(0x8003434c,0x80035aa4);return struct.unpack('>f',self.u.mem_read(self.OWNER+0x108,4))[0]
    def should_end(self,target,evade,status,busted,bailed,ready):
        self.ready=ready;u=self.u;r=self.reg
        u.mem_write(self.OWNER,bytes(0x300));u.mem_write(self.OWNER+0x9c,word(0x60009000));u.mem_write(0x60009028,word(int(target)))
        u.mem_write(self.OWNER+0x12c,real(evade));u.mem_write(self.OWNER+0x21c,word(status));u.mem_write(self.OWNER+0x114,word(int(busted))+word(int(bailed)))
        u.mem_write(self.OWNER+0x50,word(self.VT));u.mem_write(self.VT+0x20,struct.pack('>h2xI',0,0x6000f050));u.reg_write(r.UC_PPC_REG_3,self.OWNER)
        self.call(0x80035b6c,0x6000fff0);return bool(u.reg_read(r.UC_PPC_REG_3))
def verify(dol,output,cases):
    ref=Original(dol.read_bytes());rng=random.Random(0x3556c)
    with tempfile.TemporaryDirectory() as td:
        so=Path(td)/'owner.so';subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-ffp-contract=off','-shared','-fPIC','-I'+str(ROOT/'include'),str(ROOT/'source_bmw/mw_pursuit_owner.c'),'-lm','-o',str(so)],check=True)
        lib=C.CDLL(str(so));lib.mw_pursuit_owner_finish_task.argtypes=[C.POINTER(State),C.POINTER(Tail),C.c_float,C.POINTER(Commands)];lib.mw_pursuit_owner_finish_task.restype=C.c_bool
        lib.mw_pursuit_owner_busted_timer.argtypes=[C.POINTER(C.c_float),C.c_float];lib.mw_pursuit_owner_busted_timer.restype=C.c_bool
        lib.mw_pursuit_owner_should_end.argtypes=[C.c_bool,C.c_float,C.c_uint32,C.c_bool,C.c_bool,C.c_bool,C.POINTER(C.c_bool)];lib.mw_pursuit_owner_should_end.restype=C.c_bool
        for i in range(cases):
            s=State(rng.choice([0,.29,.3,6.99,7,7.01,60,rng.uniform(0,100)]),rng.uniform(0,120),rng.choice([0,2.5,2.501,100]),rng.choice([30,60,90]),0,rng.uniform(0,1),rng.uniform(-1,1),rng.uniform(-10,100),rng.uniform(-10,100),(C.c_float*3)(1,2,3),i%5,bool(i&1),bool(i&2),bool(i&4),bool(i&8),bool(i&16))
            p=Tail(True,bool(i%7),bool(i&1),bool(i&2),bool(i&4),bool(i&8),rng.choice([1,2,3]),rng.choice([2,10]),35,50,201,rng.uniform(0,1000),f32(5*.2777777910232544),rng.uniform(0,50),(C.c_float*3)(4,5,6));dt=f32(rng.choice([1/60,.1,1]))
            expected,commands=ref.finish(s,p,dt);actual=State.from_buffer_copy(bytes(s));got=Commands()
            assert lib.mw_pursuit_owner_finish_task(C.byref(actual),C.byref(p),dt,C.byref(got))
            if bytes(actual)!=bytes(expected):
                raise AssertionError((i,[(n,getattr(actual,n),getattr(expected,n)) for n,_ in State._fields_ if bytes(C.string_at(C.addressof(actual)+getattr(State,n).offset,C.sizeof(dict(State._fields_)[n])))!=bytes(C.string_at(C.addressof(expected)+getattr(State,n).offset,C.sizeof(dict(State._fields_)[n])))]))
            assert bytes(got)==bytes(commands),(i,'commands',bytes(got),bytes(commands))
            timer=f32(rng.uniform(-1,10));increment=f32(rng.uniform(-1,1));expected_timer=ref.busted_timer(timer,increment);value=C.c_float(timer)
            assert lib.mw_pursuit_owner_busted_timer(C.byref(value),increment) and real(value.value)==real(expected_timer),(i,'busted timer')
            target=bool(i&1);evade=f32(rng.choice([0,.99,1,1.01]));status=i%5;busted=bool(i&2);bailed=bool(i&4);ready=bool(i&8);expected_end=ref.should_end(target,evade,status,busted,bailed,ready);end=C.c_bool()
            assert lib.mw_pursuit_owner_should_end(target,evade,status,busted,bailed,ready,C.byref(end)) and end.value==expected_end,(i,'ShouldEnd')
    report={'source_dol_sha256':DOL_SHA256,'cases_per_consumer':cases,'mismatches':0,'whole_original_function':'AIPursuit.ShouldEnd80035B6C',
        'unchanged_original_task_windows':['8003556C..80035AA4','8003434C..80034378'],
        'limits':['Per-cop source sight timers, actual source level fields and source target speed/position are mandatory external owner observations',
            'No line-of-sight/proximity substitution, police spawning, damage, deployment or heat selection synthesized','Tail result does not claim complete OnTask or AICopManager lifecycle']}
    output.parent.mkdir(parents=True,exist_ok=True);output.write_text(json.dumps(report,indent=2)+'\n');return report
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--dol',type=Path,required=True);p.add_argument('--output',type=Path,required=True);p.add_argument('--cases',type=int,default=4096);a=p.parse_args();print(json.dumps(verify(a.dol,a.output,a.cases),indent=2))
