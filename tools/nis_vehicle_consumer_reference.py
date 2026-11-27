#!/usr/bin/env python3
"""Whole original SuspensionSpline.SetNISPosition against native consumer.

Original executable stays external; actual body getters/setters and vehicle
reset are explicit interface fixtures. Full numeric method runs unmodified.
"""
import argparse,ctypes as C,json,math,random,struct,subprocess,tempfile
from pathlib import Path
from map_recovery_contact_reference import OriginalContactReference
from vehicle_rigid_body_reference import State as Body
from nis_pose_reference import PoseReference
from unicorn.ppc_const import *
ROOT=Path(__file__).resolve().parents[1]
class State(C.Structure):
 _fields_=[('previous_nis',C.c_float*16),('constraint_angle_degrees',C.c_float),('has_position',C.c_bool),('constrained_orientation',C.c_float*16)]
class Init(C.Structure):
 _fields_=[('dimension',C.c_float*3),('radius',C.c_float),('ground_normal',C.c_float*4),('status_previous',C.c_uint16),('levers',C.c_uint8)]
Reset=C.CFUNCTYPE(C.c_int,C.c_void_p,C.POINTER(C.c_float),C.POINTER(C.c_float),C.POINTER(Body),C.POINTER(Init))
class Hooks(C.Structure):_fields_=[('reset',Reset),('context',C.c_void_p)]
def floats(x):return struct.pack('>'+str(len(x))+'f',*x)
def matrix(yaw,pitch=0,roll=0):
 # Stable orthonormal source fixtures, in Bond row-matrix convention.
 sy,cy=math.sin(yaw),math.cos(yaw);sp,cp=math.sin(pitch),math.cos(pitch);sr,cr=math.sin(roll),math.cos(roll)
 return [cy*cr+sy*sp*sr,cp*sr,-sy*cr+cy*sp*sr,0,-cy*sr+sy*sp*cr,cp*cr,sy*sr+cy*sp*cr,0,sy*cp,-sp,cy*cp,0,0,0,0,1]
class Original(OriginalContactReference):
 def __init__(self,raw):
  super().__init__(raw,None)
  self.u.reg_write(UC_PPC_REG_13,0x80506dc0);self.u.reg_write(UC_PPC_REG_2,0x80516dc0)
  self.extra_allowed=((0x80252e74,0x80253620),(0x80193010,0x801931dc),(0x801928bc,0x80192950),(0x80193780,0x80193814),(0x80193bb4,0x80193c74),(0x8005d1f0,0x8005d338),(0x8031c1c4,0x8031c3f0),(0x8031d704,0x8031d7fc),(0x8031dbac,0x8031dbb4),(0x80191938,0x80191a50),(0x80191b68,0x80191c80),(0x80191774,0x801917d0),(0x8031dad0,0x8031f500))
 def _hook(self,u,pc,size,data):
  if pc==0x80253270:self.cross=struct.unpack('>3f',u.mem_read(u.reg_read(UC_PPC_REG_1)+0x88,12))
  if pc==0x8025338c:self.clamped=struct.unpack('>16f',u.mem_read(u.reg_read(UC_PPC_REG_1)+0x48,64))
  if pc==0x6000fff0:u.emu_stop();return
  if 0x6000f000<=pc<0x6000f100:
   arg=u.reg_read(UC_PPC_REG_4)
   if pc in (0x6000f010,0x6000f020):u.reg_write(UC_PPC_REG_3,self.reset_return if pc==0x6000f010 else 1)
   if pc in (0x6000f030,0x6000f040,0x6000f050,0x6000f060):
    at={0x6000f030:0,0x6000f040:16,0x6000f050:32,0x6000f060:48}[pc];u.mem_write(0x6000a000+at,bytes(u.mem_read(arg,64 if at==48 else 12)));self.outputs[pc]=bytes(u.mem_read(arg,64 if at==48 else 12))
    if pc==0x6000f030:u.mem_write(0x6000a060,bytes(u.mem_read(arg,12)))
   if pc in (0x6000f070,0x6000f080,0x6000f090):u.reg_write(UC_PPC_REG_3,{0x6000f070:0x6000a000,0x6000f080:0x6000a010,0x6000f090:0x6000a020}[pc])
   if pc==0x6000f0a0:
    u.mem_write(arg,bytes(u.mem_read(0x6000a030,64)))
   if pc==0x6000f010:self.reset=(bytes(u.mem_read(arg,12)),bytes(u.mem_read(u.reg_read(UC_PPC_REG_5),12)))
   u.reg_write(UC_PPC_REG_PC,u.reg_read(UC_PPC_REG_LR));return
  super()._hook(u,pc,size,data)
 def call(self,state,body,incoming,dt,first=False,reset_return=True):
  u=self.u;self.pair1={};self.instructions=0;self.outputs={};self.reset=None;self.reset_return=int(reset_return)
  owner=bytearray(0x200)
  for at,p in [(0x14,0x60009100),(0x4c,0x60009200),(0x98,0x60009600),(0xd8,0x60009400)]:struct.pack_into('>I',owner,at,p)
  struct.pack_into('>f',owner,0x10c,state.constraint_angle_degrees);owner[0x110:0x150]=floats(state.previous_nis)
  u.mem_write(0x60008000,bytes(owner));u.mem_write(0x60009204,struct.pack('>I',0x60009300));u.mem_write(0x60009404,struct.pack('>I',0x60009500))
  for vt,slot,fn in [(0x60009100,0x58,0xf000),(0x60009300,0xd8,0xf010),(0x60009300,0x130,0xf020),(0x60009600,0x40,0xf000),(0x60009500,0xc0,0xf030),(0x60009500,0xc8,0xf040),(0x60009500,0xd0,0xf050),(0x60009500,0xf0,0xf060),(0x60009500,0x48,0xf070),(0x60009500,0x50,0xf080),(0x60009500,0x58,0xf090),(0x60009500,0x88,0xf0a0)]:u.mem_write(vt+slot,struct.pack('>hHI',0,0,0x60000000+fn))
  u.mem_write(0x6000a000,floats(body.position));u.mem_write(0x6000a010,floats(body.velocity));u.mem_write(0x6000a020,floats(body.angular_velocity));bm=list(body.orientation);bm[12:15]=body.position;u.mem_write(0x6000a030,floats(bm));u.mem_write(0x6000b000,floats(incoming));u.mem_write(0x7000f000,bytes(4096))
  u.reg_write(UC_PPC_REG_1,0x7000ff00);u.reg_write(UC_PPC_REG_LR,0x6000fff0);u.reg_write(UC_PPC_REG_3,0x60008000);u.reg_write(UC_PPC_REG_4,0x6000b000);u.reg_write(UC_PPC_REG_5,int(first));self.putfloating(1,dt)
  u.emu_start(0x80252e74,0x6000fff0,count=30000)
  if u.reg_read(UC_PPC_REG_PC)!=0x6000fff0:raise ValueError('Original SetNISPosition budget exceeded')
  return self.outputs,bytes(u.mem_read(0x60008110,64))
class RegistryOriginal(PoseReference):
 def _hook(self,u,pc,size,data):
  if pc==0x6000ffe0:
   self.first_flags.append(u.reg_read(UC_PPC_REG_5));u.reg_write(UC_PPC_REG_3,int(self.ready));u.reg_write(UC_PPC_REG_PC,u.reg_read(UC_PPC_REG_LR));return
  super()._hook(u,pc,size,data)
 def verify_retry(self):
  u=self.u;identity=floats(matrix(0));scene=bytearray(272);scene[0x44:0x84]=identity;scene[0x84:0xc4]=identity
  u.mem_write(0x60006000,bytes(scene));u.mem_write(0x60007000,bytes(128));u.mem_write(0x6000702c,struct.pack('>I',0x60002000));u.mem_write(0x60002040,identity)
  u.mem_write(0x80457610,struct.pack('>4I',0,0x60005000,0,0));u.mem_write(0x60005000,struct.pack('>I',0x60005080));u.mem_write(0x60005100,struct.pack('>2I',0,0x60005200));u.mem_write(0x60005238,struct.pack('>2I',0,0x6000ffe0))
  self.terrain_enabled=True;self.terrain_hit=False;self.terrain_height=0;self.first_flags=[];counters=[]
  for ready in [False,True,True]:
   self.ready=ready;self.putfloating(1,.016);self.call(0x8004ceb0,[0x60006000,0,0x60007000]);counters.append(struct.unpack('>I',u.mem_read(0x80457618,4))[0])
  if self.first_flags!=[1,1,0] or counters!=[0,1,2]:raise AssertionError(('Original registry retry differs',self.first_flags,counters))
  return dict(first_flags=self.first_flags,counters=counters)
def run(a):
 with tempfile.TemporaryDirectory() as tmp:
  tmp=Path(tmp);ver=tmp/'exports';ver.write_text('{ global: mw_nis_vehicle_*; local: *; };')
  files=['mw_nis_vehicle_consumer','mw_original_rigid_body','mw_vehicle_initialization','mw_gekko_math','mw_ai_adaptive_pid','mw_original_player_input','mw_physics_contact']
  so=tmp/'nis.so';subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-fno-fast-math','-ffp-contract=off','-ffunction-sections','-fdata-sections','-shared','-fPIC','-Wl,--gc-sections','-Wl,--version-script='+str(ver),'-I'+str(ROOT/'include'),*[str(ROOT/'source_bmw'/(x+'.c')) for x in files],'-lm','-o',str(so)],check=True)
  lib=C.CDLL(str(so));fn=lib.mw_nis_vehicle_consume;fn.argtypes=[C.POINTER(State),C.POINTER(Body),C.POINTER(Init),C.POINTER(C.c_float),C.c_bool,C.c_float,C.c_void_p];fn.restype=C.c_bool
  ref=Original(a.dol.read_bytes());rng=random.Random(0x252e74);instructions=0;mismatches=[]
  for i in range(a.cases):
   state=State();state.previous_nis[:]=matrix(rng.uniform(-3,3),rng.uniform(-.6,.6),rng.uniform(-.6,.6));state.previous_nis[12:15]=[rng.uniform(-4000,4000),rng.uniform(-30,30),rng.uniform(-4000,4000)];state.has_position=True;state.constraint_angle_degrees=[0,5,30,60,80][i%5]
   body=Body();body.orientation[:]=matrix(rng.uniform(-3,3),rng.uniform(-.6,.6),rng.uniform(-.6,.6));body.position[:]=state.previous_nis[12:15];body.velocity[:]=[rng.uniform(-30,30) for _ in range(3)];body.angular_velocity[:]=[rng.uniform(-2,2) for _ in range(3)];body.inertia[:]=[1,2,3];body.inverse_mass=.001
   incoming=(C.c_float*16)(*matrix(rng.uniform(-3,3),rng.uniform(-.6,.6),rng.uniform(-.6,.6)));incoming[12:15]=[state.previous_nis[12]+rng.uniform(-1,1),rng.uniform(-30,30),state.previous_nis[14]+rng.uniform(-1,1)];dt=C.c_float([0,1e-7,1/60,1/30,.1][i%5]).value
   outputs,prior=ref.call(state,body,incoming,dt);instructions+=ref.instructions
   if not fn(C.byref(state),C.byref(body),C.byref(Init()),incoming,False,dt,None):raise AssertionError('Native consumer rejected source fixture')
   for pc,native in [(0x6000f030,body.position),(0x6000f040,body.velocity),(0x6000f050,body.angular_velocity),(0x6000f060,state.constrained_orientation)]:
    if floats(native)!=outputs[pc]:
     errors=[(j,v,w) for j,(v,w) in enumerate(zip(native,struct.unpack('>'+str(len(native))+'f',outputs[pc]))) if floats([v])!=floats([w])]
     mismatches.append({'case':i,'setter':hex(pc),'differences':errors[:3]})
   if floats(state.previous_nis)!=prior:raise AssertionError('Original retained matrix differs')
  # Original first-pose external Reset is an explicit interface fixture here;
  # compare its exact position/forward contract plus numeric zero/reset path.
  reset_calls=[]
  native_reset_return=1
  @Reset
  def reset_fixture(ctx,p,f,b,init):
   reset_calls.append((floats(p[:3]),floats(f[:3])));return native_reset_return
  hooks=Hooks(reset_fixture,None)
  for i in range(32):
   state=State();state.constraint_angle_degrees=60;body=Body();body.orientation[:]=matrix(0);body.velocity[:]=[1,2,3];body.angular_velocity[:]=[4,5,6]
   incoming=(C.c_float*16)(*matrix(i*.1));incoming[12:15]=[i*3.,i*2.,-i*4.]
   native_reset_return=i&1
   outputs,prior=ref.call(state,body,incoming,.016,True,native_reset_return);instructions+=ref.instructions
   if not fn(C.byref(state),C.byref(body),C.byref(Init()),incoming,True,.016,C.byref(hooks)):raise AssertionError('Native first pose rejected fixture')
   if reset_calls[-1]!=ref.reset or floats(body.velocity)!=outputs[0x6000f040] or floats(body.angular_velocity)!=outputs[0x6000f050] or floats(state.previous_nis)!=prior or state.has_position!=bool(native_reset_return):raise AssertionError('Original first pose consumer differs')
  registry=RegistryOriginal(a.dol.read_bytes()).verify_retry()
  report=dict(cases=a.cases,first_pose_cases=32,first_pose_reset_false_cases=16,registry_retry=registry,original_instructions=instructions,mismatches=len(mismatches),first=mismatches[:8],boundary='Complete unchanged SetNISPosition; real external body getter/setter/reset interfaces supplied as explicit fixtures; complete AnimatedCars_SetMainAndWheels counter retry; live suspension task remains separate')
  a.output.write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report));return bool(mismatches)
if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--dol',type=Path,required=True);p.add_argument('--output',type=Path,required=True);p.add_argument('--cases',type=int,default=4096);raise SystemExit(run(p.parse_args()))
