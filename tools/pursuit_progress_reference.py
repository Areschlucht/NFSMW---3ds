#!/usr/bin/env python3
"""Original milestone/type/cop-cost/pending-bounty/profile consumer comparisons.

Original executable data stay private. Actual owner/attribute/event interfaces
are explicit boundary fixtures; core arithmetic and state consumers run unchanged.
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
class Milestone(C.Structure):_fields_=[('type_key',C.c_uint32),('challenge_key',C.c_uint32),('state',C.c_uint8),('flags',C.c_uint8),('bin',C.c_uint16),('required',C.c_float),('recorded',C.c_float)]
class Type(C.Structure):_fields_=[('key',C.c_uint32),('flags',C.c_uint32),('current',C.c_float),('best',C.c_float)]
class Trap(C.Structure):_fields_=[('flags',C.c_uint16),('bin',C.c_uint16),('key',C.c_uint32),('trigger',C.c_uint32),('required_mps',C.c_float),('recorded_mps',C.c_float)]
class Cop(C.Structure):_fields_=[('bonus_timer',C.c_float),('multiplier',C.c_uint32),('destroyed',C.c_uint32),('pending',C.c_int32)]
class Clock(C.Structure):_fields_=[('duration',C.c_float),('bonus_timer',C.c_float),('pending',C.c_int32)]
class Profile(C.Structure):_fields_=[('bounty',C.c_uint32),('evaded',C.c_uint16),('busted',C.c_uint16)]
class Cost(C.Structure):_fields_=[(k,C.c_int32) for k in ('cops_destroyed','heli_spawns','roadblocks_deployed','cops_damaged','traffic_hit','spikes_deployed','heli_spikes_deployed','cop_cars_deployed','support_deployed','property_damage_value')]
def bits(x):return struct.pack('>f',x)
class Original(OriginalContactReference):
    OWNER=0x60001000;MANAGER=0x60002000;PERP=0x60010000
    def __init__(self,raw):
        if hashlib.sha256(raw).hexdigest()!=DOL_SHA256:raise ValueError('Unexpected executable')
        super().__init__(raw,None)
        self.extra_allowed=((0x801b4b34,0x801b4d68),(0x801b50c4,0x801b513c),
            (0x801ae548,0x801ae704),(0x80030a8c,0x80030cfc),(0x80023c9c,0x80023dec),
            (0x8002fe4c,0x8002fec0),(0x80167afc,0x80167b74),
            (0x801adb18,0x801adc68),(0x800344cc,0x800344fc),(0x8003473c,0x80034798),(0x800350e0,0x80035134))
        self.mode='';self.value=0;self.points=250;self.window=10;self.race=0;self.awards=[];self.reports=[]
    def ret(self,value=None):
        if value is not None:self.u.reg_write(self.reg.UC_PPC_REG_3,value)
        self.u.reg_write(self.reg.UC_PPC_REG_PC,self.u.reg_read(self.reg.UC_PPC_REG_LR))
    def _hook(self,u,pc,size,data):
        r=self.reg;a,b,c=(u.reg_read(r.UC_PPC_REG_3+i) for i in range(3))
        if self.mode=='observe' and 0x6000f100<=pc<=0x6000f140 and pc%16==0:
            self.ret(self.observations[(pc-0x6000f100)//16]);return
        if 0x6000f000<=pc<=0x6000f050 and pc%16==0:
            if pc==0x6000f000:self.ret(0x60004000)
            elif pc==0x6000f010:self.ret(0x60005000)
            elif pc==0x6000f020:self.ret(0x60007000)
            elif pc==0x6000f030:self.ret(0x60008000)
            else:
                u.reg_write(r.UC_PPC_REG_3,self.PERP)
                u.reg_write(r.UC_PPC_REG_PC,0x80023d44 if pc==0x6000f040 else 0x80023c9c)
            return
        if pc==0x80055410:self.ret(self.type_key);return
        if pc==0x801956e8:self.ret(0x11223344);return
        if pc==0x801a7320:self.ret(self.race);return
        if pc==0x8019480c:self.ret(0x6000d000);return
        if pc==0x80057250:
            if self.mode=='cop':
                if b==0xc07c8040:u.mem_write(0x60006000,struct.pack('>i',self.points));self.ret(0x60006000)
                elif b==0xbef78612:u.mem_write(0x60009000,bits(self.window));self.ret(0x60009000)
                else:raise ValueError('Unexpected scoring attribute')
            else:
                if b!=0x8e1904c7:raise ValueError('Unexpected milestone reward attribute')
                u.mem_write(0x60007600,struct.pack('>I',5000));self.ret(0x60007600)
            return
        if pc==0x801b4734:self.putfloating(1,self.value);self.ret();return
        if pc==0x801eb8d0:self.ret(0x60007800);return
        if pc==0x801e2318:self.reports.append(b);self.ret();return
        if pc in (0x801bbb04,0x801bbaf8):self.ret(0x60006000 if pc==0x801bbb04 else 0x60006100);return
        if pc==0x80057fc8:self.ret(0x60006200 if a==0x60006000 else 0x60006300);return
        if pc==0x8005691c:
            u.mem_write(a,bytes(20));u.mem_write(a+8,struct.pack('>II',0x60006400,1));u.mem_write(0x60006400,struct.pack('>I',0x60007000));self.ret(a);return
        if pc in (0x801bca28,0x801bc74c):u.mem_write(a,bytes(4));self.ret();return
        if pc==0x8020bf34:self.ret();return
        if pc==0x801a43ec:self.ret(0);return
        if pc in (0x801c5690,0x80056ab0,0x801b0210,0x80166a1c,0x80166b64):self.ret();return
        if pc==0x801c5b30:self.awards.append(C.c_int32(a).value);self.ret();return
        if pc==0x801afe94:self.ret(self.OWNER);return
        if pc==0x801afec4:self.ret(0);return
        if pc==0x801ae548 and self.mode in ('cop','clock','observe'):
            self.reports.append((b,self.floating(1)));self.ret();return
        super()._hook(u,pc,size,data)
    def call(self,pc,owner=None,values=(),r4=0,r5=0,r6=0,end=0x6000fff0,stack_words=()):
        u=self.u;r=self.reg;self.pair1={};self.instructions=0
        u.mem_write(0x7000f000,bytes(4096));u.reg_write(r.UC_PPC_REG_1,0x7000ff00)
        for reg,value in ((r.UC_PPC_REG_3,self.OWNER if owner is None else owner),(r.UC_PPC_REG_4,r4),(r.UC_PPC_REG_5,r5),(r.UC_PPC_REG_6,r6),(r.UC_PPC_REG_LR,0x6000fff0)):u.reg_write(reg,value)
        for off,value in stack_words:u.mem_write(0x7000ff00+off,struct.pack('>I',value))
        for i,value in enumerate(values):self.putfloating(i+1,value)
        u.emu_start(pc,end,count=20000,timeout=300000)
        if u.reg_read(r.UC_PPC_REG_PC)!=end:raise ValueError('Pursuit reference budget exceeded')
        return u.reg_read(r.UC_PPC_REG_3)
    def milestone(self,x,value,mode,escaped=False):
        self.mode='milestone';self.value=value;self.reports=[];self.awards=[]
        self.u.mem_write(self.OWNER,struct.pack('>IIBBHff',x.type_key,x.challenge_key,x.state,x.flags,x.bin,x.required,x.recorded))
        pc={'goal':0x801b4b34,'progress':0x801b4b6c,'end':0x801b4bc4}[mode]
        result=self.call(pc,values=[value],r4=int(escaped))
        raw=bytes(self.u.mem_read(self.OWNER,20));out=Milestone(*struct.unpack('>IIBBHff',raw))
        return out,bool(result),bool(self.reports),self.awards
    def type_track(self,x,value,milestone,world):
        self.mode='track';self.type_key=x.key;self.reports=[];self.awards=[];u=self.u
        u.mem_write(self.OWNER,struct.pack('>IIBBHff',milestone.type_key,milestone.challenge_key,milestone.state,milestone.flags,milestone.bin,milestone.required,milestone.recorded))
        u.mem_write(self.MANAGER+0xa4,struct.pack('>I',0x60004000));u.mem_write(0x60004004,struct.pack('>I',0x60004100))
        node=bytearray(40);struct.pack_into('>IIffI',node,16,x.key,x.key,x.current,x.best,x.flags);u.mem_write(0x60004100,bytes(node))
        u.mem_write(0x8041d30c,struct.pack('>I',0x60009000));u.mem_write(0x60009000+0x1aa4,struct.pack('>I',0 if world else 1))
        self.call(0x801ae548,self.MANAGER,[value],r4=0x60007000)
        raw=bytes(u.mem_read(0x60004100,40));out=Type(x.key,x.flags,*struct.unpack_from('>ff',raw,24))
        m=Milestone(*struct.unpack('>IIBBHff',bytes(u.mem_read(self.OWNER,20))))
        return out,m,bool(self.reports)
    def trap(self,x,speed):
        self.mode='trap';self.u.mem_write(self.OWNER,struct.pack('>HHIIff',x.flags,x.bin,x.key,x.trigger,x.required_mps,x.recorded_mps))
        self.call(0x801b50c4,values=[speed]);return Trap(*struct.unpack('>HHIIff',bytes(self.u.mem_read(self.OWNER,20))))
    def interfaces(self,world,race):
        self.race=race;u=self.u
        u.mem_write(0x8041d30c,struct.pack('>I',0x60020000));u.mem_write(0x60020000+0x1aa4,struct.pack('>I',0 if world else 1));u.mem_write(0x60020000+0x1aac,struct.pack('>I',0x60022000))
        u.mem_write(0x60003004,struct.pack('>I',0x60003100));u.mem_write(0x60004004,struct.pack('>I',0x60004100))
        u.mem_write(self.OWNER+0x50,struct.pack('>I',0x60004200));u.mem_write(0x6000d004,struct.pack('>I',0x6000e000));u.mem_write(0x6000b004,struct.pack('>I',0x6000b100))
        for table,offset,target in ((0x60003100,0x160,0x6000f000),(0x60004100,0x130,0x6000f010),(0x60003100,0xa0,0x6000f020),(0x60004200,0x288,0x6000f030),(0x6000e000,0x78,0x6000f040),(0x6000b100,0x80,0x6000f050)):
            u.mem_write(table+offset,struct.pack('>h2xI',0,target))
        u.mem_write(self.OWNER+0x9c,struct.pack('>I',0x6000a000));u.mem_write(0x6000a018,struct.pack('>I',0x6000b000));u.mem_write(0x6000b000,struct.pack('>I',0x6000c000))
    def cop(self,x,points,window,world,race,stats):
        self.mode='cop';self.points=points;self.window=window;self.reports=[];u=self.u
        u.mem_write(self.OWNER,bytes(0x300));u.mem_write(self.PERP,bytes(0x800));self.interfaces(world,race)
        u.mem_write(self.OWNER+0xd0,struct.pack('>I',int(stats)));u.mem_write(self.OWNER+0x11c,struct.pack('>fI',x.bonus_timer,x.multiplier));u.mem_write(self.OWNER+0x16c,struct.pack('>I',x.destroyed));u.mem_write(self.PERP+0x798,struct.pack('>i',x.pending))
        self.call(0x80030a8c,r4=0x60003000)
        return Cop(*struct.unpack('>fI',bytes(u.mem_read(self.OWNER+0x11c,8))),struct.unpack('>I',bytes(u.mem_read(self.OWNER+0x16c,4)))[0],struct.unpack('>i',bytes(u.mem_read(self.PERP+0x798,4)))[0])
    def clock(self,x,dt,status,rep,world,race,stats):
        self.mode='clock';self.reports=[];u=self.u;r=self.reg
        u.mem_write(self.OWNER,bytes(0x300));u.mem_write(self.PERP,bytes(0x800));self.interfaces(world,race)
        u.mem_write(self.OWNER+0xd0,struct.pack('>I',int(stats)));u.mem_write(self.OWNER+0xdc,bits(x.duration));u.mem_write(self.OWNER+0x11c,bits(x.bonus_timer));u.mem_write(self.OWNER+0x164,struct.pack('>i',rep));u.mem_write(self.PERP+0x794,struct.pack('>i',x.pending))
        u.reg_write(r.UC_PPC_REG_28,self.OWNER);u.reg_write(r.UC_PPC_REG_25,0x6000b000);self.putfloating(24,x.duration);self.putfloating(29,dt)
        if status!=2:self.call(0x800344cc,end=0x800344fc)
        self.call(0x8003473c,end=0x80034798);self.call(0x800350e0,end=0x80035134)
        return Clock(struct.unpack('>f',bytes(u.mem_read(self.OWNER+0xdc,4)))[0],struct.unpack('>f',bytes(u.mem_read(self.OWNER+0x11c,4)))[0],struct.unpack('>i',bytes(u.mem_read(self.PERP+0x794,4)))[0])
    def observe(self,cost,lifetime,normal,cop,status):
        self.mode='observe';self.reports=[];self.observations=[cost,status,lifetime,normal,cop];u=self.u;r=self.reg
        self.interfaces(True,0)
        pursuit,perp=0x60026000,0x60027000
        u.mem_write(pursuit+4,struct.pack('>I',0x60028000));u.mem_write(perp+4,struct.pack('>I',0x60029000))
        for table,offset,target in ((0x60028000,0x1c8,0x6000f100),(0x60028000,0x230,0x6000f110),(0x60029000,0x40,0x6000f120),(0x60029000,0x88,0x6000f130),(0x60029000,0x90,0x6000f140)):
            u.mem_write(table+offset,struct.pack('>h2xI',0,target))
        u.reg_write(r.UC_PPC_REG_11,pursuit);u.reg_write(r.UC_PPC_REG_24,0x80420000)
        self.call(0x801adb18,end=0x801adc68,stack_words=((8,pursuit),(12,perp)))
        return self.reports
    def cost(self,x):
        raw=bytearray(0x1c0)
        for off,(name,_) in zip((0x16c,0x180,0x188,0x18c,0x198,0x1ac,0x1b0,0x1b4,0x1b8,0x1a4),Cost._fields_):struct.pack_into('>i',raw,off,getattr(x,name))
        self.u.mem_write(self.OWNER,bytes(raw));return C.c_int32(self.call(0x8002fe4c)).value
    def profile(self,x,pending,escaped):
        self.mode='profile';self.u.mem_write(self.OWNER,bytes(0x40));self.u.mem_write(self.OWNER+0x10,struct.pack('>IHH',x.bounty,x.evaded,x.busted))
        self.call(0x80167afc,r4=0,r5=pending,r6=int(escaped));return Profile(*struct.unpack('>IHH',bytes(self.u.mem_read(self.OWNER+0x10,8))))

def verify(dol,output,cases):
    ref=Original(dol.read_bytes());rng=random.Random(0x1b4bc4)
    with tempfile.TemporaryDirectory() as td:
        so=Path(td)/'progress.so';subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-ffp-contract=off','-shared','-fPIC','-I'+str(ROOT/'include'),str(ROOT/'source_bmw/mw_pursuit_progress.c'),'-lm','-o',str(so)],check=True)
        lib=C.CDLL(str(so))
        signatures={'milestone_goal':([C.POINTER(Milestone),C.c_float,C.POINTER(C.c_bool)],C.c_bool),'milestone_progress':([C.POINTER(Milestone),C.c_float,C.POINTER(C.c_bool)],C.c_bool),'milestone_end':([C.POINTER(Milestone),C.c_bool,C.c_float,C.POINTER(C.c_bool)],C.c_bool),
            'type_track':([C.POINTER(Type),C.c_float,C.POINTER(C.c_bool)],C.c_bool),'speedtrap_notify':([C.POINTER(Trap),C.c_float,C.POINTER(C.c_bool)],C.c_bool),'cost_to_state':([C.POINTER(Cost)],C.c_int32),
            'cop_score':([C.POINTER(Cop),C.c_int32,C.c_float,C.c_bool,C.c_bool],C.c_bool),'clock_score':([C.POINTER(Clock),C.c_float,C.c_uint32,C.c_int32,C.c_bool,C.c_bool],C.c_bool),'profile_commit':([C.POINTER(Profile),C.c_uint32,C.c_bool],C.c_bool)}
        for name,(args,result) in signatures.items():fn=getattr(lib,'mw_pursuit_'+name);fn.argtypes=args;fn.restype=result
        for i in range(cases):
            m=Milestone(0x850a64bc,0x462e0490,i%5,i%4,15,rng.choice([2,120,240]),rng.uniform(0,300));value=C.c_float(rng.choice([m.required,m.required-1,m.required+1,rng.uniform(0,500)])).value
            expected,goal,_,_=ref.milestone(m,value,'goal');got=C.c_bool();assert lib.mw_pursuit_milestone_goal(C.byref(m),value,C.byref(got)) and got.value==goal
            expected,_,at_stake,_=ref.milestone(m,value,'progress');actual=Milestone.from_buffer_copy(bytes(m));assert lib.mw_pursuit_milestone_progress(C.byref(actual),value,C.byref(got));assert bytes(actual)==bytes(expected) and got.value==at_stake,(i,'progress')
            escaped=i%2==0;expected,_,_,awards=ref.milestone(m,value,'end',escaped);actual=Milestone.from_buffer_copy(bytes(m));assert lib.mw_pursuit_milestone_end(C.byref(actual),escaped,value,C.byref(got));assert bytes(actual)==bytes(expected) and got.value==bool(awards),(i,'end')
            t=Type(m.type_key,i%4,rng.uniform(-1,500),rng.choice([-1,rng.uniform(0,500)]));world=i%3!=0
            expected,expected_m,report=ref.type_track(t,value,m,world);actual=Type.from_buffer_copy(bytes(t));actual_m=Milestone.from_buffer_copy(bytes(m));best=C.c_bool()
            assert lib.mw_pursuit_type_track(C.byref(actual),value,C.byref(best))
            reached=False
            if best.value and world:assert lib.mw_pursuit_milestone_progress(C.byref(actual_m),value,C.byref(got));reached=got.value
            assert bytes(actual)==bytes(expected) and bytes(actual_m)==bytes(expected_m) and reached==report,(i,'track')
            trap=Trap(i%8,15,0xa3d3f573,0,36.11,0);expected=ref.trap(trap,value);assert lib.mw_pursuit_speedtrap_notify(C.byref(trap),value,C.byref(got));assert bytes(trap)==bytes(expected),(i,'trap')
            score=Cop(C.c_float(rng.uniform(-1,120)).value,i%4,rng.randrange(1000),rng.randrange(100000));points=rng.choice([250,500,2500,5000,20000,100000]);window=C.c_float(rng.choice([10,120])).value;race=8 if i%7==0 else 0;credit=world or race==8
            stats=i%5!=0;expected=ref.cop(score,points,window,world,race,stats);assert lib.mw_pursuit_cop_score(C.byref(score),points,window,stats,credit);assert bytes(score)==bytes(expected),(i,'cop',bytes(score).hex(),bytes(expected).hex())
            clock=Clock(C.c_float(rng.choice([9.99,10,59.99,120,rng.uniform(0,10000)])).value,C.c_float(rng.uniform(-1,120)).value,rng.randrange(100000));dt=C.c_float(rng.choice([.001,.0166666675,.1,31])).value;status=i%5;rep=rng.choice([0,5,10,100,25000])
            expected=ref.clock(clock,dt,status,rep,world,race,stats);assert lib.mw_pursuit_clock_score(C.byref(clock),dt,status,rep,stats,credit);assert bytes(clock)==bytes(expected),(i,'clock',bytes(clock).hex(),bytes(expected).hex())
            cost=Cost(*[C.c_int32(rng.getrandbits(32)).value for _ in range(10)]);assert lib.mw_pursuit_cost_to_state(C.byref(cost))==ref.cost(cost),(i,'cost')
            lifetime=C.c_int32(rng.getrandbits(32)).value;normal=rng.randrange(10000000);cop_pending=rng.randrange(10000000);cost_value=lib.mw_pursuit_cost_to_state(C.byref(cost))
            reports=ref.observe(cost_value,lifetime,normal,cop_pending,i%5)
            assert reports==[(0x803ecd1c,C.c_float(cost_value).value),(0x803ecd38,C.c_float(lifetime).value),(0x803ecd48,C.c_float(C.c_int32(normal+cop_pending).value).value)],(i,'manager observations',reports)

            profile=Profile(rng.getrandbits(32),rng.randrange(65536),rng.randrange(65536));pending=rng.getrandbits(32);expected=ref.profile(profile,pending,escaped);assert lib.mw_pursuit_profile_commit(C.byref(profile),pending,escaped);assert bytes(profile)==bytes(expected),(i,'profile')
    report={'source_dol_sha256':DOL_SHA256,'cases_per_consumer':cases,'whole_original_functions':['GMilestone.ValueMeetsGoal','GMilestone.NotifyProgress','GMilestone.NotifyPursuitOver','GManager.TrackValue','GSpeedTrap.NotifyTriggered','AIPursuit.IncNumCopsDestroyed','AIPursuit.CalcTotalCostToState','FECareerRecord.CommitPursuitCarData'],
        'original_manager_observation_window':'801ADB18..801ADC68',
        'original_clock_windows':['800344CC..800344FC','8003473C..80034798','800350E0..80035134'],
        'mismatches':0,'limits':['Virtual owner, source attribute lookup, message/event submission and container-history operations are explicit boundaries',
            'Cop comparison executes actual AIPerpVehicle.AddToPendingRepPointsFromCopDestruction; clock comparison executes actual normal counterpart',
            'Clock windows are numeric task pieces, not complete AIPursuit.OnTask/world pursuit AI',
            'No original game code or private source data exported']}
    output.parent.mkdir(parents=True,exist_ok=True);output.write_text(json.dumps(report,indent=2)+'\n');return report
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--dol',type=Path,required=True);p.add_argument('--output',type=Path,required=True);p.add_argument('--cases',type=int,default=4096)
    a=p.parse_args();print(json.dumps(verify(a.dol,a.output,a.cases),indent=2))
