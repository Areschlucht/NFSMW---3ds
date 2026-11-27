#!/usr/bin/env python3
"""Whole original AIVehiclePid::OnSteering and base reverse-override calls."""
import argparse,ctypes as C,json,math,random,struct,subprocess,tempfile
from pathlib import Path
from ai_adaptive_pid_reference import Original as AdaptiveOriginal,State as AdaptiveState
from vehicle_race_ai_reference import Output as Controls,ROOT,real
from vehicle_dolphin_frsqrte import DolphinFrsqrteReference
from vehicle_ppc_reference import DOL_SHA256
class Average(C.Structure):_fields_=[('data',C.c_float*5),('total',C.c_float),('average',C.c_float),('count',C.c_uint32),('index',C.c_uint32)]
class Error(C.Structure):_fields_=[(n,Average) for n in ('times','integral','derivative')]+[(n,C.c_float) for n in ('frequency','current_error','previous_error')]
class State(C.Structure):_fields_=[('body',Error),('heading',Error),('adaptive',AdaptiveState)]
class Input(C.Structure):
 _fields_=[(n,C.c_float*3) for n in ('position','destination','forward','linear_velocity')]+[(n,C.c_float) for n in ('desired_speed','speed_xz','current_speed','maximum_steering','seconds')]+[(n,C.c_uint32) for n in ('drive_flags','driver_class')]+[('source_tick',C.c_int32)]+[(n,C.c_bool) for n in ('input_present','suspension_present','collision_body_present','transmission_present','is_reversing','reverse_override','road_nav_destination_present')]+[('road_nav_destination',C.c_float*3),('control_handbrake',C.c_float)]
class Output(C.Structure):_fields_=[('controls',Controls)]+[(n,C.c_bool) for n in ('steering_behind_present','steering_behind','destination_present')]+[('destination',C.c_float*3)]
def floats(v):return struct.pack('>'+str(len(v))+'f',*v)
class Reference(AdaptiveOriginal):
 OWNER=0x6000d000
 def __init__(self,raw,sqrt):
  super().__init__(raw);self.sqrt_reference=sqrt
  self.extra_allowed+=((0x80026158,0x80026854),(0x8001dee0,0x8001e4e4),(0x80193010,0x801931dc),(0x801932e0,0x8019330c),(0x801933d8,0x80193498),(0x8031c1c4,0x8031c3f0),(0x8031d704,0x8031d7fc),(0x8031dbac,0x8031dbb4),(0x80208ec4,0x80208fa4),(0x802090b4,0x80209190),(0x802099cc,0x80209a74))
  self.u.reg_write(self.reg.UC_PPC_REG_13,0x80506dc0);self.u.reg_write(self.reg.UC_PPC_REG_2,0x80516dc0)
  heading=[0,0,3,-1,6,-2.05,9,-3.5,12,-4.94,15,-6.14,18,-7.35,21,-8.55,24,-9.4,27,-10]
  self.u.mem_write(0x804568ec,floats(heading));self.u.mem_write(0x8045693c,struct.pack('>II',0x804568ec,10))
  for address,data in ((0x80456994,0x80415380),(0x804569a8,0x804153a8),(0x804569bc,0x804153d0)):self.u.mem_write(address,struct.pack('>IfffI',10,0,160,9/160,data))
 def _hook(self,u,pc,size,data):
  if getattr(self,'in_owner_constructor',False) and pc==0x8001c5e4:
   u.reg_write(self.reg.UC_PPC_REG_PC,u.reg_read(self.reg.UC_PPC_REG_LR));return
  if pc in (0x6000f200,0x6000f210):
   u.reg_write(self.reg.UC_PPC_REG_3,1 if pc==0x6000f200 else 0);u.reg_write(self.reg.UC_PPC_REG_PC,u.reg_read(self.reg.UC_PPC_REG_LR));return
  if pc in (0x80026734,0x8001e3b4):self.behind_written=True
  if pc in (0x802ff654,0x8030e298):
   if pc==0x802ff654:
    if u.reg_read(self.reg.UC_PPC_REG_4)!=1:raise AssertionError('Unexpected occlusion update')
    self.occlusion_updated=True
   else:u.reg_write(self.reg.UC_PPC_REG_3,0)
   u.reg_write(self.reg.UC_PPC_REG_PC,u.reg_read(self.reg.UC_PPC_REG_LR));return
  if 0x6000f000<=pc<0x6000f130:
   r=self.reg;x=self.input;slot=(pc-0x6000f000)//16
   pointers={0:0x60003000,6:0x60005000,7:0x60007000,9:0x60000600,11:0x60000640,15:0x60000800,17:0x60000680}
   if slot in pointers:u.reg_write(r.UC_PPC_REG_3,pointers[slot])
   elif slot in (1,2,3,13,18):u.reg_write(r.UC_PPC_REG_3,{1:0,2:int(x.reverse_override),3:x.drive_flags,13:int(x.is_reversing),18:x.driver_class}[slot])
   elif slot in (4,5):self.commands.append((5 if slot==4 else 3,0,real(self.floating(1))))
   elif slot in (8,12,14):self.putfloating(1,{8:x.speed_xz,12:x.maximum_steering,14:x.current_speed}[slot])
   elif slot==10:u.mem_write(u.reg_read(r.UC_PPC_REG_4),floats(x.forward))
   elif slot==16:
    self.destination=bytes(u.mem_read(u.reg_read(r.UC_PPC_REG_4),12));u.mem_write(0x60001088,self.destination)
   u.reg_write(r.UC_PPC_REG_PC,u.reg_read(r.UC_PPC_REG_LR));return
  if pc==0x6000f130:
   u.reg_write(self.reg.UC_PPC_REG_3,0x60000700);u.reg_write(self.reg.UC_PPC_REG_PC,u.reg_read(self.reg.UC_PPC_REG_LR));return
  if pc==0x6000f140:
   self.commands.append((4,u.reg_read(self.reg.UC_PPC_REG_4),real(0)));u.reg_write(self.reg.UC_PPC_REG_PC,u.reg_read(self.reg.UC_PPC_REG_LR));return
  super()._hook(u,pc,size,data)
 def compare_owner_constructor(self,state,special):
  previous=self.OWNER;u=self.u;self.heap=0x60010000;u.mem_write(0x60001000,bytes(1904));u.mem_write(0x60000200,bytes(32))
  if special:
   u.mem_write(0x6000104c,struct.pack('>I',0x60005000));u.mem_write(0x60005000,struct.pack('>II',0,0x60006000))
   for off,stub in ((0x68,0x6000f200),(0xb8,0x6000f210)):u.mem_write(0x60006000+off,struct.pack('>h2xI',0,stub))
  self.extra_allowed+=((0x80025820,0x80025ba4),);self.in_owner_constructor=True;self.OWNER=0x60001000
  try:
   self.call(0x80025820,[0,0],r4=0x60000200)
   owner=bytes(u.mem_read(0x60001000,1904));self.OWNER=struct.unpack_from('>I',owner,0x760)[0]
   self.compare(state.adaptive,('owner constructor',special))
   p=state.adaptive.parameters
   config=struct.pack('>6fIf6f3f3ff3f',*[x for pair in p.term_clamp for x in pair],p.adaptation_rule,p.time_slice,*[x for pair in p.coefficient_clamp for x in pair],*p.threshold,*p.gain,p.alpha,*state.adaptive.coefficient)
   if bytes(u.mem_read(self.OWNER,96))!=config:raise AssertionError(('owner configuration',special))
   for off in (0x754,0x758):
    at=struct.unpack_from('>I',owner,off)[0];raw=bytes(u.mem_read(at,132))
    for k in range(3):
     if raw[k*40:k*40+4]!=bytes([4,5,0,0]) or raw[k*40+8:k*40+16]!=bytes(8) or raw[k*40+20:k*40+40]!=bytes(20):raise AssertionError(('owner error constructor',special,k))
    if raw[120:132]!=floats([30,0,0]):raise AssertionError(('owner error frequency',special))
   if owner[0x768:0x770]!=bytes(8):raise AssertionError('Source throttle/previous-speed constructor')
  finally:self.in_owner_constructor=False;self.OWNER=previous
 def errors_write(self,state):
  for index,name in enumerate(('body','heading')):
   error=getattr(state,name);at=0x60000400+index*256;raw=bytearray(132)
   for k,n in enumerate(('times','integral','derivative')):
    a=getattr(error,n);off=k*40;raw[off:off+4]=bytes([4,5,a.count,a.index]);struct.pack_into('>ffI',raw,off+8,a.total,a.average,at+off+20);struct.pack_into('>5f',raw,off+20,*a.data)
   struct.pack_into('>3f',raw,120,error.frequency,error.current_error,error.previous_error);self.u.mem_write(at,bytes(raw))
 def errors_read(self):
  result=[]
  for index in range(2):
   error=Error();raw=bytes(self.u.mem_read(0x60000400+index*256,132))
   for k,n in enumerate(('times','integral','derivative')):
    a=getattr(error,n);off=k*40;a.count=raw[off+2];a.index=raw[off+3];a.total,a.average=struct.unpack_from('>2f',raw,off+8);a.data[:]=struct.unpack_from('>5f',raw,off+20)
   error.frequency,error.current_error,error.previous_error=struct.unpack_from('>3f',raw,120);result.append(error)
  return result
 def steer(self,state,x,entry=0x80026158,reversing_speed=False):
  self.input=x;self.commands=[];self.destination=None;self.behind_written=False;self.occlusion_updated=False;self.errors_write(state)
  u=self.u;r=self.reg;owner=bytearray(0x800)
  for off,v in ((0x54,0x60002000),(0xd4,x.drive_flags),(0xe8,0x60009000 if x.input_present else 0),(0xe0,0x6000b000 if x.suspension_present else 0),(0xdc,0x6000e000 if x.transmission_present else 0),(0xd8,0x60007000),(0x754,0x60000400),(0x758,0x60000500),(0x760,self.OWNER),(0xac,int(reversing_speed)),(0xb0,1)):struct.pack_into('>I',owner,off,v)
  owner[0x88:0x94]=floats(x.destination);struct.pack_into('>f',owner,0x84,x.desired_speed);u.mem_write(0x60001000,bytes(owner))
  for obj,vt in ((0x60003000,0x60004000),(0x60005000,0x60006000),(0x60007000,0x60008000),(0x60009000,0x6000a000),(0x6000b000,0x6000c000),(0x6000e000,0x6000e400)):u.mem_write(obj,struct.pack('>II',0,vt))
  for table,off,slot in ((0x60002000,0x18,0),(0x60004000,0x68,1),(0x60002000,0x30,2),(0x60002000,0x38,3),(0x6000a000,0x30,4),(0x6000a000,0x60,5),(0x60002000,0x10,6),(0x60006000,0xa8,7),(0x60008000,0x68,8),(0x60006000,0xc8,9),(0x60008000,0x70,10),(0x60008000,0x50,11),(0x6000c000,0xe0,12),(0x6000e400,0x30,13),(0x60004000,0x128,14),(0x60002000,0x98,15),(0x60002000,0x80,16),(0x6000a000,0x18,17),(0x60004000,0xb8,18),(0x60008000,0x150,19),(0x60008000,0x10,9),(0x6000e400,0x20,20)):u.mem_write(table+off,struct.pack('>h2xI',0,0x6000f000+slot*16))
  u.mem_write(0x60000600,floats(x.position));u.mem_write(0x60000640,floats(x.linear_velocity));u.mem_write(0x60000680,bytes(28)+real(x.control_handbrake));u.mem_write(0x600008a4,floats(x.road_nav_destination));matrix=[1.,0,0,0,0,1,0,0,*x.forward,0,0,0,0,1];u.mem_write(0x60000700,floats(matrix));u.mem_write(0x804800c0,struct.pack('>i',x.source_tick))
  u.mem_write(0x7000f000,bytes(4096));self.pair1={};self.instructions=0
  for reg,v in ((r.UC_PPC_REG_1,0x7000ff00),(r.UC_PPC_REG_3,0x60001000),(r.UC_PPC_REG_LR,0x6000fff0)):u.reg_write(reg,v)
  if hasattr(self,'prepare_world'):self.prepare_world(state,x)
  self.putfloating(1,x.seconds);u.emu_start(entry,0x6000fff0,count=150000,timeout=1000000)
  if u.reg_read(r.UC_PPC_REG_PC)!=0x6000fff0:raise ValueError('Original steering budget exhausted')
  return self.commands,self.errors_read(),bool(struct.unpack('>I',bytes(u.mem_read(0x600010b0,4)))[0])
def verify(dol,dolphin,output,cases):
 rng=random.Random(0x26158);counts={'gated':0,'pid':0,'reverse_override':0,'destination_updates':0}
 with tempfile.TemporaryDirectory(prefix='mw-ai-steer-') as tmp,DolphinFrsqrteReference(dolphin) as sqrt:
  so=Path(tmp)/'steer.so';subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-fno-fast-math','-ffp-contract=off','-shared','-fPIC','-I'+str(ROOT/'include'),*[str(ROOT/'source_bmw'/name) for name in ('mw_original_race_ai.c','mw_ai_adaptive_pid.c','mw_gekko_math.c')],'-lm','-o',str(so)],check=True)
  lib=C.CDLL(str(so));init=lib.mw_original_race_ai_steering_init;init.argtypes=[C.POINTER(State),C.c_bool];init.restype=C.c_bool;fn=lib.mw_original_race_ai_steering_step;fn.argtypes=[C.POINTER(State),C.POINTER(Input),C.POINTER(Output)];fn.restype=C.c_bool
  ref=Reference(dol.read_bytes(),sqrt);state=State();tick=100
  for special in (False,True):
   assert init(C.byref(state),special);ref.compare_owner_constructor(state,special)
  for i in range(cases):
   if i%128==0:
    assert init(C.byref(state),bool((i//128)%2));ref.construct(0,C.c_float(.1).value);ref.write_config(state.adaptive)
   x=Input();x.position[:]=[rng.uniform(-500,500),rng.uniform(-20,20),rng.uniform(-500,500)];angle=rng.uniform(-math.pi,math.pi);x.forward[:]=[math.sin(angle),rng.uniform(-.2,.2),math.cos(angle)];targetangle=angle+rng.uniform(-1,1);distance=rng.uniform(3,100);x.destination[:]=[x.position[0]+math.sin(targetangle)*distance,x.position[1],x.position[2]+math.cos(targetangle)*distance];x.road_nav_destination[:]=x.destination
   x.linear_velocity[:]=[rng.uniform(-20,20),rng.uniform(-3,3),rng.uniform(-20,20)];x.speed_xz=rng.choice([0,.01,.5,1,5,9.999999,10,30]);x.current_speed=rng.uniform(-3,30);x.maximum_steering=rng.uniform(.02,.12);x.desired_speed=rng.choice([0,10,30]);x.seconds=rng.choice([1/60,1/30]);x.drive_flags=3 if i%13 else 0;x.driver_class=i%3;x.input_present=i%19!=0;x.suspension_present=True;x.collision_body_present=True;x.transmission_present=i%11!=0;x.is_reversing=i%7==0;x.reverse_override=i%17==0;x.road_nav_destination_present=True;x.control_handbrake=0 if i%5 else 1;tick+=rng.randint(90,140);x.source_tick=tick
   commands,errors,behind=ref.steer(state,x);o=Output()
   if not fn(C.byref(state),C.byref(x),C.byref(o)):raise AssertionError(('native rejected',i))
   actual=[(c.kind,c.gear,real(c.value)) for c in o.controls.commands[:o.controls.count]]
   if actual!=commands or bytes(state.body)!=bytes(errors[0]) or bytes(state.heading)!=bytes(errors[1]):raise AssertionError((i,'controls/errors',commands,actual))
   ref.compare(state.adaptive,('steering',i))
   if o.steering_behind_present!=ref.behind_written or (o.steering_behind_present and o.steering_behind!=behind):raise AssertionError((i,'behind'))
   if o.destination_present!=(ref.destination is not None) or (o.destination_present and floats(o.destination)!=ref.destination):raise AssertionError((i,'destination'))
   counts['gated' if not o.controls.count else 'reverse_override' if x.reverse_override else 'pid']+=1
   if o.destination_present:counts['destination_updates']+=1
 report={'source_dol_sha256':DOL_SHA256,'complete_original_pid_steering_calls':cases,'complete_original_derived_pid_constructors':2,'persistent_continuation_steps':cases-cases//128,'float_bit_or_command_mismatches':0,'coverage':counts,'limitations':['AIVehicle base owner constructor is an explicit interface boundary; entire derived PID constructor executes unchanged','Actual physical/interface values and post-occlusion WRoadNav selected destination are external reference boundaries','Normal/path planning itself remains separately source supplied','Not complete race-AI or vehicle trajectories']}
 output.parent.mkdir(parents=True,exist_ok=True);output.write_text(json.dumps(report,indent=2)+'\n');return report
if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--dol',type=Path,required=True);p.add_argument('--dolphin',type=Path,required=True);p.add_argument('--output',type=Path,required=True);p.add_argument('--cases',type=int,default=4096);a=p.parse_args();print(json.dumps(verify(a.dol,a.dolphin,a.output,a.cases),indent=2))
