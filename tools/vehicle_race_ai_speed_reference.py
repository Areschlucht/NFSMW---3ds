#!/usr/bin/env python3
"""Whole original GetPotentialSpeed calls for normal race/drag owner state."""
import argparse,ctypes as C,hashlib,json,random,struct,subprocess,tempfile
from pathlib import Path
from map_recovery_contact_reference import OriginalContactReference
from vehicle_dolphin_frsqrte import DolphinFrsqrteReference
from vehicle_ppc_reference import DOL_SHA256
ROOT=Path(__file__).resolve().parents[1]
def floats(a):return struct.pack('>'+str(len(a))+'f',*a)
class Input(C.Structure):
 _fields_=[(n,C.c_float) for n in ('curvature','skill','start_grip','end_grip','top_speed','ai_speed_multiplier')]+[(n,C.c_bool) for n in ('is_drag','future_road_blocked','pursuit_present','pursuit_is_jerk')]
class Reference(OriginalContactReference):
 def __init__(self,raw,sqrt):
  if hashlib.sha256(raw).hexdigest()!=DOL_SHA256:raise ValueError('Unexpected original executable')
  super().__init__(raw,sqrt);self.extra_allowed=((0x800191d8,0x80019a2c),(0x80208ec4,0x80208fa4))
  for address,data in ((0x804567c0,0x8041531c),(0x8045675c,0x804152ec),(0x80456770,0x804152f4)):
   self.u.mem_write(address,struct.pack('>IfffI',2,0,1,1,data))
 def _hook(self,u,pc,size,data):
  r=self.reg;x=self.input
  if pc==0x80057250:
   if u.reg_read(r.UC_PPC_REG_4)!=0xec57e16b or u.reg_read(r.UC_PPC_REG_5)!=0:raise AssertionError('Unexpected attrib lookup')
   u.reg_write(r.UC_PPC_REG_3,0x6000a000);u.reg_write(r.UC_PPC_REG_PC,u.reg_read(r.UC_PPC_REG_LR));return
  if 0x6000f000<=pc<0x6000f040:
   slot=(pc-0x6000f000)//16
   u.reg_write(r.UC_PPC_REG_3,[0x60005000,0x60004000,0x6000b000 if x.pursuit_present else 0,int(x.pursuit_is_jerk)][slot]);u.reg_write(r.UC_PPC_REG_PC,u.reg_read(r.UC_PPC_REG_LR));return
  super()._hook(u,pc,size,data)
 def apply(self,x):
  self.input=x;self.pair1={};self.instructions=0;u=self.u;r=self.reg;owner=bytearray(192)
  struct.pack_into('>I',owner,0x40,0x60002000);struct.pack_into('>3f',owner,0xa8,x.start_grip,x.end_grip,x.top_speed);u.mem_write(0x60001000,bytes(owner))
  u.mem_write(0x60002000,struct.pack('>II',0,0x60003000));u.mem_write(0x6000b000,struct.pack('>II',0,0x6000c000));u.mem_write(0x6000a000,floats([x.ai_speed_multiplier]));u.mem_write(0x600052c0,bytes([int(x.future_road_blocked)]))
  for table,off,slot in ((0x60003000,0x98,0),(0x60003000,0x130,1),(0x60003000,0x148,2),(0x6000c000,0x250,3)):u.mem_write(table+off,struct.pack('>h2xI',0,0x6000f000+slot*16))
  u.mem_write(0x7000f000,bytes(4096))
  for reg,v in ((r.UC_PPC_REG_1,0x7000ff00),(r.UC_PPC_REG_3,0x60001000),(r.UC_PPC_REG_4,int(x.is_drag)),(r.UC_PPC_REG_LR,0x6000fff0)):u.reg_write(reg,v)
  self.putfloating(1,x.curvature);self.putfloating(2,x.skill);u.emu_start(0x80019284,0x6000fff0,count=30000,timeout=500000)
  if u.reg_read(r.UC_PPC_REG_PC)!=0x6000fff0:raise ValueError('Original speed function budget exceeded')
  return floats([self.floating(1)])
def verify(dol,dolphin,output,cases):
 rng=random.Random(0x19284);coverage={'normal':0,'drag':0,'closed_road':0,'zero_top_speed':0,'pursuit_is_jerk':0}
 with tempfile.TemporaryDirectory(prefix='mw-ai-speed-') as tmp,DolphinFrsqrteReference(dolphin) as sqrt:
  so=Path(tmp)/'ai.so';subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-fno-fast-math','-ffp-contract=off','-shared','-fPIC','-I'+str(ROOT/'include'),str(ROOT/'source_bmw/mw_original_race_ai.c'),str(ROOT/'source_bmw/mw_ai_adaptive_pid.c'),str(ROOT/'source_bmw/mw_gekko_math.c'),'-lm','-o',str(so)],check=True)
  lib=C.CDLL(str(so));fn=lib.mw_original_race_ai_potential_speed;fn.argtypes=[C.POINTER(Input),C.POINTER(C.c_float)];fn.restype=C.c_bool;ref=Reference(dol.read_bytes(),sqrt)
  for i in range(cases):
   x=Input();x.curvature=rng.choice([0,1e-7,-1e-7,rng.uniform(-.3,.3)]);x.skill=rng.choice([-1,0,.5,.99999994,1,2,rng.random()]);x.start_grip=rng.uniform(.6,1.8);x.end_grip=x.start_grip+rng.uniform(.1,2);x.top_speed=0 if i%23==0 else rng.uniform(10,100);x.ai_speed_multiplier=rng.uniform(.6,1.4);x.is_drag=i%5==0;x.future_road_blocked=i%7==0;x.pursuit_present=i%3==0;x.pursuit_is_jerk=i%11==0
   expected=ref.apply(x);actual=C.c_float();assert fn(C.byref(x),C.byref(actual))
   if floats([actual.value])!=expected:raise AssertionError((i,expected.hex(),floats([actual.value]).hex(),{n:getattr(x,n) for n,_ in x._fields_}))
   coverage['drag' if x.is_drag else 'normal']+=1
   if not x.is_drag and x.future_road_blocked:coverage['closed_road']+=1
   if x.top_speed==0:coverage['zero_top_speed']+=1
   if x.pursuit_present and x.pursuit_is_jerk:coverage['pursuit_is_jerk']+=1
 report={'source_dol_sha256':DOL_SHA256,'complete_original_normal_race_potential_speed_calls':cases,'float_bit_mismatches':0,'coverage':coverage,'source_tables':{'cornering':[.36000001430511475,.8999999761581421],'normal_speed':[.8500000238418579,1],'drag_speed':[.8500000238418579,1],'skill_range':[0,1]},'limitations':['Source action bIsPursuitMode=false only; separate pursuit-target strategy branch not included','Real action grip/top speed, curvature/skill, attribspeed multiplier and optional pursuit getters supplied as explicit reference boundaries','Not complete desired-path producer or complete vehicle/race AI']}
 output.parent.mkdir(parents=True,exist_ok=True);output.write_text(json.dumps(report,indent=2)+'\n');return report
if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--dol',type=Path,required=True);p.add_argument('--dolphin',type=Path,required=True);p.add_argument('--output',type=Path,required=True);p.add_argument('--cases',type=int,default=4096);a=p.parse_args();print(json.dumps(verify(a.dol,a.dolphin,a.output,a.cases),indent=2))
