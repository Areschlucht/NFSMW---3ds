#!/usr/bin/env python3
"""Unchanged original Chassis DoSleep/DoTireHeat calls versus native helpers.

External virtual getters expose supplied physical snapshots; final commands are
captured at their actual interfaces. All source branch, transform and arithmetic
instructions execute unchanged. This is bounded stage evidence, not a complete
vehicle trajectory or console hardware verification.
"""
import argparse, ctypes as C, hashlib, json, random, struct, subprocess, tempfile
from pathlib import Path
from map_recovery_contact_reference import OriginalContactReference
from vehicle_ppc_reference import DOL_SHA256
from vehicle_dolphin_frsqrte import DolphinFrsqrteReference
from vehicle_rigid_body_reference import State as BodyState
ROOT=Path(__file__).resolve().parents[1]
class Input(C.Structure):
 _fields_=[('body_matrix',C.c_float*16)]+[(n,C.c_float*3) for n in ('local_linear_velocity','local_angular_velocity','angular_velocity_world','force_world','torque_world')]+[(n,C.c_float) for n in ('speed','throttle','brake','handbrake')]+[(n,C.c_uint32) for n in ('common_flags','contact_count','wheel_count')]+[('has_had_collision',C.c_bool)]
class Output(C.Structure):
 _fields_=[('source_result',C.c_uint32)]+[(n,C.c_bool) for n in ('damp_present','wrench_present','linear_present','angular_present')]+[('damp_argument',C.c_float),('zero_wheel_mask',C.c_uint32)]+[(n,C.c_float*3) for n in ('force','torque','linear_velocity','angular_velocity')]
def floats(v):return struct.pack('>'+str(len(v))+'f',*v)
class OriginalTailReference(OriginalContactReference):
 def __init__(self,raw,sqrt):
  if hashlib.sha256(raw).hexdigest()!=DOL_SHA256:raise ValueError('Unexpected source executable')
  super().__init__(raw,sqrt);self.extra_allowed=((0x802446f0,0x80244afc),(0x80244330,0x80244450),(0x80234f0c,0x80235030),(0x801933d8,0x80193458),(0x801935a4,0x80193650),(0x80239698,0x8023971c),(0x801931c0,0x801931dc))
 def damp(self,state,argument):
  self.pair1={};self.instructions=0;u=self.u;r=self.reg
  u.mem_write(0x60001088,struct.pack('>I',0x60002000));u.mem_write(0x60002000,struct.pack('>I',0x60004000))
  fields=(('velocity',0x20),('angular_velocity',0x30),('force',0x50),('torque',0x60))
  for name,offset in fields:u.mem_write(0x60004000+offset,floats(getattr(state,name)))
  u.mem_write(0x7000f000,bytes(4096))
  for reg,v in ((r.UC_PPC_REG_1,0x7000ff00),(r.UC_PPC_REG_3,0x60001000),(r.UC_PPC_REG_LR,0x6000fff0)):u.reg_write(reg,v)
  self.putfloating(1,argument);u.emu_start(0x80239698,0x6000fff0,count=30000,timeout=500000)
  if u.reg_read(r.UC_PPC_REG_PC)!=0x6000fff0:raise ValueError('Original Damp budget exceeded')
  return b''.join(bytes(u.mem_read(0x60004000+offset,12)) for _,offset in fields)
 def _hook(self,u,pc,size,data):
  if 0x6000f000<=pc<0x6000f0c0:
   r=self.reg;x=self.input;slot=(pc-0x6000f000)//16
   if slot==0:u.reg_write(r.UC_PPC_REG_3,0x60004000)
   elif slot==1:u.reg_write(r.UC_PPC_REG_3,x.contact_count)
   elif slot==2:u.reg_write(r.UC_PPC_REG_3,x.wheel_count)
   elif slot==3:u.reg_write(r.UC_PPC_REG_3,int(x.has_had_collision))
   elif slot==4:self.commands.append(('damp',floats([self.floating(1)])))
   elif slot==5:self.commands.append(('wheel',u.reg_read(r.UC_PPC_REG_4),floats([self.floating(1)])))
   elif slot in (6,7):u.reg_write(r.UC_PPC_REG_3,0x6000b000+(slot-6)*16)
   elif slot==8:self.commands.append(('wrench',bytes(u.mem_read(u.reg_read(r.UC_PPC_REG_4),12)),bytes(u.mem_read(u.reg_read(r.UC_PPC_REG_5),12))))
   elif slot in (9,10):self.commands.append(('linear' if slot==9 else 'angular',bytes(u.mem_read(u.reg_read(r.UC_PPC_REG_4),12))))
   elif slot==11:self.putfloating(1,self.slips[u.reg_read(r.UC_PPC_REG_4)])
   u.reg_write(r.UC_PPC_REG_PC,u.reg_read(r.UC_PPC_REG_LR));return
  return super()._hook(u,pc,size,data)
 def apply(self,x,heat=None,slips=(),dt=0,entry=None):
  self.input=x;self.slips=slips;self.commands=[];self.pair1={};self.instructions=0;u=self.u;r=self.reg
  owner=bytearray(0x100)
  for off,v in ((0x38,0x60002000),(0x54,0x60006000),(0x58,0x60005000)):struct.pack_into('>I',owner,off,v)
  if heat is not None:struct.pack_into('>f',owner,0x90,heat)
  u.mem_write(0x60001000,bytes(owner))
  u.mem_write(0x60002000,struct.pack('>II',0,0x60003000));u.mem_write(0x60004000,struct.pack('>II',0,0x60007000)+bytes(0x80)+struct.pack('>I',0x60009000));u.mem_write(0x60005000,struct.pack('>II',0,0x60008000))
  u.mem_write(0x60009000,struct.pack('>I',0x6000a000));u.mem_write(0x6000a070,floats(x.body_matrix))
  u.mem_write(0x6000b000,floats(x.force_world)+bytes(4)+floats(x.torque_world))
  for table,off,slot in ((0x60003000,0xa8,0),(0x60006000,0xa0,1),(0x60006000,0x18,2),(0x60008000,0x88,3),(0x60008000,0x30,4),(0x60006000,0xb0,5),(0x60008000,0x120,6),(0x60008000,0x128,7),(0x60007000,0x110,8),(0x60007000,0xc8,9),(0x60007000,0xd0,10),(0x60006000,0x68,11)):
   u.mem_write(table+off,struct.pack('>h2xI',0,0x6000f000+slot*16))
  u.mem_write(0x60007150,struct.pack('>h2xI',0,0x80234f0c))
  common=bytearray(0xd0);common[:64]=floats(x.body_matrix)
  for off,v in ((0x40,x.local_linear_velocity),(0x60,x.angular_velocity_world),(0x90,x.local_angular_velocity)):common[off:off+12]=floats(v)
  for off,v in ((0x4c,x.throttle),(0x5c,x.brake),(0x7c,x.handbrake),(0xbc,x.speed),(0xc0,dt)):struct.pack_into('>f',common,off,v)
  struct.pack_into('>I',common,0xc4,x.common_flags);u.mem_write(0x6000c000,bytes(common));u.mem_write(0x7000f000,bytes(4096))
  for reg,v in ((r.UC_PPC_REG_1,0x7000ff00),(r.UC_PPC_REG_3,0x60001000),(r.UC_PPC_REG_4,0x6000c000),(r.UC_PPC_REG_LR,0x6000fff0)):u.reg_write(reg,v)
  u.emu_start(entry if entry is not None else (0x802446f0 if heat is None else 0x80244330),0x6000fff0,count=30000,timeout=500000)
  if u.reg_read(r.UC_PPC_REG_PC)!=0x6000fff0:raise ValueError('Original source budget exceeded')
  return (u.reg_read(r.UC_PPC_REG_3),self.commands) if heat is None else bytes(u.mem_read(0x60001090,4))
def commands(o):
 out=[]
 if o.damp_present:out.append(('damp',floats([o.damp_argument])))
 for i in range(4):
  if o.zero_wheel_mask&(1<<i):out.append(('wheel',i,floats([0])))
 if o.wrench_present:out.append(('wrench',floats(o.force),floats(o.torque)))
 if o.linear_present:out.append(('linear',floats(o.linear_velocity)))
 if o.angular_present:out.append(('angular',floats(o.angular_velocity)))
 return o.source_result,out

def verify(dol,dolphin,output,cases):
 rng=random.Random(0x2446f0);counts={str(i):0 for i in range(3)}
 with tempfile.TemporaryDirectory(prefix='mw-tail-') as tmp,DolphinFrsqrteReference(dolphin) as sqrt:
  libpath=Path(tmp)/'tail.so'
  subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-Wno-misleading-indentation','-fno-fast-math','-ffp-contract=off','-shared','-fPIC','-I'+str(ROOT/'include'),str(ROOT/'source_bmw/mw_chassis_tail.c'),str(ROOT/'source_bmw/mw_original_rigid_body.c'),str(ROOT/'source_bmw/mw_gekko_math.c'),'-lm','-o',str(libpath)],check=True)
  lib=C.CDLL(str(libpath));fn=lib.mw_chassis_sleep_commands;fn.argtypes=[C.POINTER(Input),C.POINTER(Output)];fn.restype=C.c_bool
  heatfn=lib.mw_chassis_tire_heat;heatfn.argtypes=[C.c_float,C.c_uint32,C.POINTER(C.c_float),C.c_uint32,C.c_float,C.POINTER(C.c_float)];heatfn.restype=C.c_bool
  dampfn=lib.mw_chassis_body_damp;dampfn.argtypes=[C.POINTER(BodyState),C.c_float];dampfn.restype=C.c_bool
  ref=OriginalTailReference(dol.read_bytes(),sqrt)
  for i in range(cases):
   x=Input();x.body_matrix[:]=(1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1)
   # Source transforms execute a transposed physical orientation independently.
   if i%3:x.body_matrix[:]=(0.6,0,-0.8,0,0,1,0,0,0.8,0,0.6,0,0,0,0,1)
   for n in ('local_linear_velocity','local_angular_velocity','force_world','torque_world'):getattr(x,n)[:]=[rng.uniform(-50,50) for _ in range(3)]
   x.angular_velocity_world[:]=([0,0,0] if i%4==0 else [rng.uniform(-.2,.2) for _ in range(3)])
   x.speed=([0,1e-7,1e-6,.49999997,.5,.75,.99999994,1,1.00000012][i%9] if i%2 else rng.uniform(0,1.2))
   x.throttle=0 if i%5 else .3;x.brake=i%2;x.handbrake=(i//2)%2;x.common_flags=1 if i%11==0 else 0;x.wheel_count=4;x.contact_count=4 if i%3 else 2;x.has_had_collision=i%7==0
   o=Output();assert fn(C.byref(x),C.byref(o));expected=ref.apply(x);actual=commands(o)
   if expected!=actual:raise AssertionError(('sleep',i,expected,actual))
   counts[str(o.source_result)]+=1
   slip=(C.c_float*4)(*[rng.uniform(-1,1) for _ in range(4)]);heat=C.c_float(rng.uniform(-.1,1.1)).value;dt=C.c_float(rng.choice([0,1/60,1/30,.5])).value;nextheat=C.c_float()
   assert heatfn(heat,x.common_flags,slip,4,dt,C.byref(nextheat));expected=ref.apply(x,heat,list(slip),dt)
   if floats([nextheat.value])!=expected:raise AssertionError(('heat',i,expected.hex(),floats([nextheat.value]).hex()))
   body=BodyState()
   for name in ('velocity','angular_velocity','force','torque'):getattr(body,name)[:]=[rng.uniform(-10000,10000) for _ in range(3)]
   argument=C.c_float(rng.choice([0,1,-1,.5,rng.uniform(-2,2)])).value
   expected=ref.damp(body,argument);assert dampfn(C.byref(body),argument)
   actual=b''.join(floats(getattr(body,n)) for n in ('velocity','angular_velocity','force','torque'))
   if expected!=actual:raise AssertionError(('damp',i,expected.hex(),actual.hex()))
 report={'source_dol_sha256':DOL_SHA256,'complete_original_sleep_calls':cases,'complete_original_heat_calls':cases,'complete_original_damp_calls':cases,'sleep_branches':counts,'float_bit_mismatches':0,'boundaries':'Physical snapshot virtual getters and captured final command interfaces; unchanged internal transformations/arithmetic','limitations':['Bounded stages; not whole-vehicle trajectories','Gekko paired-single instruction model and pinned Dolphin frsqrte, not hardware trace']}
 output.parent.mkdir(parents=True,exist_ok=True);output.write_text(json.dumps(report,indent=2)+'\n');return report
if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--dol',type=Path,required=True);p.add_argument('--dolphin',type=Path,required=True);p.add_argument('--output',type=Path,required=True);p.add_argument('--cases',type=int,default=4096);a=p.parse_args();print(json.dumps(verify(a.dol,a.dolphin,a.output,a.cases),indent=2))
