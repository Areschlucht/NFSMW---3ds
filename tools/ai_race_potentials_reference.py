#!/usr/bin/env python3
"""Run unchanged complete AIActionRace::ComputePotentials with explicit owners.
All external vehicle/attribute getters are supplied fixture interfaces. Original
math, source downforce/NOS helpers, player-list traversal and state writes run.
"""
import argparse,ctypes as C,json,random,struct,subprocess,tempfile
from pathlib import Path
from map_recovery_contact_reference import OriginalContactReference
from unicorn.ppc_const import *

class Vehicle(C.Structure):
 _fields_=[('ai_present',C.c_bool),('performance_present',C.c_bool),('performance',C.c_float*3),('mass',C.c_float),('static_grip',C.c_float*2),('aero_coefficient',C.c_float),('gravity',C.c_float),('top_speed',C.c_float),('nos_boost',C.c_float),('nos_capacity',C.c_float)]
class Input(C.Structure):
 _fields_=[('manager_present',C.c_bool),('event_present',C.c_bool),('perpetrator_racer_present',C.c_bool),('perpetrator_attrib_present',C.c_bool),('manager_mode',C.c_int32),('event_skill',C.c_float),('pursuit',C.c_bool),('flee',C.c_bool),('owner',Vehicle),('players',C.POINTER(Vehicle)),('player_count',C.c_size_t)]
class State(C.Structure):
 _fields_=[('performance_bias',C.c_float*3),('nos_capability',C.c_float),('usable_nos',C.c_float),('bottle_time',C.c_float),('start_grip',C.c_float),('end_grip',C.c_float),('top_speed',C.c_float)]
class Reference(OriginalContactReference):
 def __init__(self,raw):
  super().__init__(raw,None);self.extra_allowed=((0x800184a0,0x80019158),(0x80042658,0x80042670),(0x80223adc,0x80223afc),(0x80223cd0,0x80223d30));self.instances={};self.objects={};self.ais={};self.refspecs={}
 def ret(self,value=None):
  if value is not None:self.u.reg_write(UC_PPC_REG_3,value)
  self.u.reg_write(UC_PPC_REG_PC,self.u.reg_read(UC_PPC_REG_LR))
 def _hook(self,u,pc,size,data):
  if pc==0x6000fff0:u.emu_stop();return
  at=u.reg_read(UC_PPC_REG_3)
  if pc==0x6000f100:
   v=self.objects[at];u.mem_write(u.reg_read(UC_PPC_REG_4),struct.pack('>3f',*v.performance));self.ret(v.performance_present);return
  if pc==0x6000f104:self.ret(at+0x300);return
  if pc==0x6000f108:self.ret(0);return
  if pc==0x6000f10c:self.ret(0x60002000 if self.input.perpetrator_racer_present else 0);return
  if pc==0x6000f110:self.putfloating(1,self.ais[at].top_speed);self.ret();return
  if pc==0x8019480c:
   v=self.objects[at-0x80];self.ret(at+0x10 if v.ai_present else 0);return
  if pc==0x800569f8:
   old=u.reg_read(UC_PPC_REG_4);u.mem_write(at,bytes(u.mem_read(old,20)));self.instances[at]=self.instances[old];self.ret(at);return
  if pc==0x80056970:
   role,base=self.refspecs[u.reg_read(UC_PPC_REG_4)];offset={0xafa210f0:0x400,0xbd38d1ca:0x500,0x7c90bb38:0x600,0xb1669f64:0x700}[role]
   u.mem_write(at,struct.pack('>5I',0,1,base+offset,0,0));self.instances[at]=(base,role);self.ret(at);return
  if pc==0x80056ab0:self.ret();return
  if pc==0x80057250:
   key=u.reg_read(UC_PPC_REG_4)
   if at==0x60002040:
    if key!=0xb1ece070:raise ValueError('Original event skill field differs')
    self.ret(0x60002080);return
   base,role=self.instances[at]
   if role!='pvehicle' or key not in (0xafa210f0,0xbd38d1ca,0x7c90bb38,0xb1669f64):raise ValueError(('Unexpected attribute query',hex(at),hex(key)))
   ptr=base+0xb00+{0xafa210f0:0,0xbd38d1ca:16,0x7c90bb38:32,0xb1669f64:48}[key];self.refspecs[ptr]=(key,base);self.ret(ptr);return
  if pc==0x801e9c48:raise ValueError('Fixture omitted an actual required provider')
  return super()._hook(u,pc,size,data)
 def vehicle(self,base,v):
  u=self.u;self.objects[base]=v;self.ais[base+0x90]=v;u.mem_write(base,bytes(0xc00));vt=base+0x100;aivt=base+0xa00
  u.mem_write(base,struct.pack('>2I',base+0x80,vt));u.mem_write(base+0x90,struct.pack('>2I',base+0x80,aivt))
  for off,target in [(0x1b0,0x6000f100),(0x98,0x6000f104),(0x1a0,0x6000f108),(0xa8,0x6000f10c)]:u.mem_write(vt+off,struct.pack('>H2xI',0,target))
  u.mem_write(aivt+0xf0,struct.pack('>H2xI',0,0x6000f110))
  u.mem_write(base+0x300,struct.pack('>5I',0,1,base+0x340,0,0));self.instances[base+0x300]=(base,'pvehicle')
  u.mem_write(base+0x340+0x38,struct.pack('>f',v.mass));u.mem_write(base+0x400+0x68,struct.pack('>f',v.aero_coefficient));u.mem_write(base+0x500+0x38,struct.pack('>2f',*v.static_grip));u.mem_write(base+0x600+0xf0,struct.pack('>f',v.gravity));u.mem_write(base+0x700+4,struct.pack('>f',C.c_float(v.nos_boost-1).value));u.mem_write(base+0x700+0x10,struct.pack('>f',v.nos_capacity))
 def apply(self,x,state):
  self.input=x;u=self.u;self.instances={};self.objects={};self.ais={};self.refspecs={};self.pair1={};self.instructions=0
  self.vehicle(0x60003000,x.owner)
  for i in range(x.player_count):self.vehicle(0x60010000+i*0x1000,x.players[i])
  u.mem_write(0x60002000,bytes(0x100));u.mem_write(0x60002004,struct.pack('>I',0x60002040 if x.perpetrator_attrib_present else 0));u.mem_write(0x60002080,struct.pack('>f',x.event_skill))
  u.mem_write(0x60008000,bytes(0x2000));u.mem_write(0x8041d30c,struct.pack('>I',0x60008000 if x.manager_present else 0));u.mem_write(0x60009aa8,struct.pack('>2I',x.manager_mode,1 if x.event_present else 0))
  u.mem_write(0x80480964,struct.pack('>I',0x6000c000));u.mem_write(0x8048096c,struct.pack('>I',x.player_count))
  for i in range(x.player_count):u.mem_write(0x6000c000+i*4,struct.pack('>I',0x60010000+i*0x1000))
  action=0x60001000;u.mem_write(action,bytes(192));u.mem_write(action+0x3c,struct.pack('>I',0x60003000));u.mem_write(action+0x84,struct.pack('>I',0x60003000));u.mem_write(action+0x68,struct.pack('>I',x.pursuit));u.mem_write(action+0x70,struct.pack('>I',x.flee));u.mem_write(action+0x90,struct.pack('>9f',*struct.unpack('<9f',bytes(state))))
  for r,v in [(UC_PPC_REG_1,0x7000fc00),(UC_PPC_REG_3,action),(UC_PPC_REG_LR,0x6000fff0)]:u.reg_write(r,v)
  u.emu_start(0x800184a0,0x6000fff0,count=50000,timeout=200000)
  if u.reg_read(UC_PPC_REG_PC)!=0x6000fff0:raise ValueError('Original potential call budget exceeded')
  return struct.unpack('>9I',bytes(u.mem_read(action+0x90,36)))

def run(a):
 root=Path(__file__).resolve().parents[1];ref=Reference(a.dol.read_bytes());rng=random.Random(0xcafe15);instructions=0
 with tempfile.TemporaryDirectory() as td:
  lib=Path(td)/'potentials.so';subprocess.run(['cc','-shared','-fPIC','-std=c11','-O2','-Wall','-Wextra','-Werror','-ffp-contract=off','-I'+str(root/'include'),str(root/'source_bmw/mw_ai_race_potentials.c'),'-lm','-o',str(lib)],check=True)
  fn=C.CDLL(str(lib)).mw_ai_race_compute_potentials;fn.argtypes=[C.POINTER(Input),C.POINTER(State)];fn.restype=C.c_bool
  def vehicle():
   v=Vehicle();v.ai_present=rng.choice([True,True,False]);v.performance_present=rng.choice([True,True,False]);v.performance[:]=[rng.uniform(0,1) for _ in range(3)];v.mass=rng.uniform(500,2500);v.static_grip[:]=[rng.uniform(.7,3) for _ in range(2)];v.aero_coefficient=rng.uniform(0,.8);v.gravity=-9.812800407409668;v.top_speed=rng.uniform(20,120);v.nos_boost=rng.choice([1,1.25,1.5,1.75,2,2.5]);v.nos_capacity=rng.choice([0,2,5,10]);return v
  stock_cases=0
  for case in range(a.cases):
   count=case%5;players=(Vehicle*count)(*[vehicle() for _ in range(count)]);x=Input(manager_present=case%11!=0,event_present=case%13!=0,perpetrator_racer_present=case%7!=0,perpetrator_attrib_present=case%17!=0,manager_mode=1 if case%9==0 else 2,event_skill=rng.uniform(0,1.5),pursuit=case%19==0,flee=case%23==0,owner=vehicle(),players=players,player_count=count);state=State();state.performance_bias[:]=[rng.uniform(0,1) for _ in range(3)]
   wanted=ref.apply(x,state);instructions+=ref.instructions
   if not fn(C.byref(x),C.byref(state)):raise ValueError(('Native rejected original finite input',case))
   got=struct.unpack('<9I',bytes(state))
   if got!=wanted:raise ValueError(('Original potential state differs',case,[i for i in range(9) if got[i]!=wanted[i]],wanted,got))
  if a.stock_manifest:
   profiles=json.loads(a.stock_manifest.read_text())['profiles']
   def source_vehicle(entry):
    fields=entry['fields'];v=Vehicle(ai_present=True,performance_present=True)
    v.performance[:]=entry['source_stock_performance'];v.mass=fields['pvehicle/MASS']['value'];v.static_grip[:]=fields['tires/STATIC_GRIP']['value'];v.aero_coefficient=fields['chassis/AERO_COEFFICIENT']['value'];v.gravity=fields['rigidbodyspecs/GRAVITY']['value'];v.top_speed=entry['actual_ai_top_speed'];v.nos_boost=fields['nos/TORQUE_BOOST']['value']+1;v.nos_capacity=fields['nos/NOS_CAPACITY']['value'];return v
   starters=[e for e in profiles if e['profile'] in ('gti','cobaltss','is300','punto')]
   if len(starters)!=4:raise ValueError('Original starter profiles missing')
   for owner in profiles:
    for player in starters:
     for skill in (0.,.5,.9):
      players=(Vehicle*1)(source_vehicle(player));x=Input(manager_present=True,event_present=True,perpetrator_racer_present=True,perpetrator_attrib_present=True,manager_mode=2,event_skill=skill,owner=source_vehicle(owner),players=players,player_count=1);state=State()
      wanted=ref.apply(x,state);instructions+=ref.instructions
      if not fn(C.byref(x),C.byref(state)) or struct.unpack('<9I',bytes(state))!=wanted:raise ValueError(('Original stock potential differs',owner['profile'],player['profile'],skill))
      stock_cases+=1
 report={'schema':1,'complete_original_cases':a.cases+stock_cases,'synthetic_owner_boundary_cases':a.cases,'actual_stock_profile_cases':stock_cases,'original_instructions':instructions,'mismatches':0,'limits':['External actual vehicle attributes/interfaces/Performance getters supplied as explicit fixtures','Complete ComputePotentials and original downforce/NOS numeric callees run unmodified','VEHICLE_PLAYERS list, not opponent roster; original task invocation/tuning providers remain callers']};a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--dol',type=Path,required=True);p.add_argument('--output',type=Path,required=True);p.add_argument('--stock-manifest',type=Path);p.add_argument('--cases',type=int,default=4096);run(p.parse_args())
