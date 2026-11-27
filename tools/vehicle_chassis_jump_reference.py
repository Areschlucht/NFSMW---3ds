#!/usr/bin/env python3
"""Complete unchanged original DoJumpStabilizer versus native numeric stage."""
import argparse,ctypes as C,json,random,struct,subprocess,tempfile,math
from pathlib import Path
from vehicle_chassis_tail_reference import OriginalTailReference,Input,floats,ROOT
from vehicle_dolphin_frsqrte import DolphinFrsqrteReference
from vehicle_ppc_reference import DOL_SHA256
class JumpState(C.Structure):_fields_=[('jump_time',C.c_float),('jump_altitude',C.c_float)]
class JumpInput(C.Structure):
 _fields_=[('body_matrix',C.c_float*16)]+[(n,C.c_float*3) for n in ('linear_velocity','local_angular_velocity','inertia')]+[('ground_plane',C.c_float*4)]+[(n,C.c_float) for n in ('mass','speed','seconds')]+[('contact_count',C.c_uint32),('collision_body_present',C.c_bool),('is_in_ground_contact',C.c_bool)]
class JumpOutput(C.Structure):_fields_=[('wrench_present',C.c_bool),('force',C.c_float*3),('torque',C.c_float*3)]
class Reference(OriginalTailReference):
 def __init__(self,raw,sqrt):
  super().__init__(raw,sqrt)
  self.extra_allowed+=((0x80245960,0x80245f18),(0x80193010,0x8019310c),(0x801931c0,0x8019321c),(0x801932e0,0x8019330c),(0x80193458,0x80193498),(0x80041a80,0x80041ac0),(0x802090b4,0x80209190))
  self.u.mem_write(0x80489e90,floats([0,0,.4,.15,2,5]));self.u.mem_write(0x80489ea8,struct.pack('>II',0x80489e90,3))
 def _hook(self,u,pc,size,data):
  r=self.reg
  if pc in (0x80245c9c,0x80245e7c,0x80245ea8):self.trace.append((hex(pc),[self.floating(k) for k in (1,27,29,31)],bytes(u.mem_read(u.reg_read(r.UC_PPC_REG_1)+0x18,12)).hex(),bytes(u.mem_read(u.reg_read(r.UC_PPC_REG_1)+0x38,12)).hex()))
  if pc in (0x80245afc,0x80245c00,0x80245dd4,0x80245e5c):self.visited.add(pc)
  if pc==0x80245960:
   x=self.jump
   if not x.collision_body_present:u.mem_write(0x60001058,bytes(4))
   u.mem_write(0x60001088,floats([self.state.jump_time,self.state.jump_altitude]))
   u.mem_write(0x6000c050,floats(x.linear_velocity));u.mem_write(0x6000c0a0,floats(x.inertia)+floats([x.mass]))
   for off,slot in ((0xf8,12),(0x108,13)):u.mem_write(0x60008000+off,struct.pack('>h2xI',0,0x6000f000+slot*16))
   u.mem_write(0x6000b100,floats(x.ground_plane))
  if pc==0x6000f0c0:
   u.reg_write(r.UC_PPC_REG_3,int(self.jump.is_in_ground_contact));u.reg_write(r.UC_PPC_REG_PC,u.reg_read(r.UC_PPC_REG_LR));return
  if pc==0x6000f0d0:
   u.reg_write(r.UC_PPC_REG_3,0x6000b100);u.reg_write(r.UC_PPC_REG_PC,u.reg_read(r.UC_PPC_REG_LR));return
  super()._hook(u,pc,size,data)
 def jump_apply(self,state,x):
  self.jump=x;self.state=state;self.visited=set();self.trace=[];dummy=Input();dummy.body_matrix[:]=x.body_matrix;dummy.contact_count=x.contact_count;dummy.wheel_count=4;dummy.speed=x.speed
  dummy.local_angular_velocity[:]=x.local_angular_velocity
  _,commands=super().apply(dummy,dt=x.seconds,entry=0x80245960)
  return bytes(self.u.mem_read(0x60001088,8)),commands
def verify(dol,dolphin,output,cases):
 rng=random.Random(0x245960);branches={'none':0,'wrench':0};source_paths={hex(p):0 for p in (0x80245afc,0x80245c00,0x80245dd4,0x80245e5c)}
 with tempfile.TemporaryDirectory(prefix='mw-jump-') as tmp,DolphinFrsqrteReference(dolphin) as sqrt:
  so=Path(tmp)/'jump.so';subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-fno-fast-math','-ffp-contract=off','-shared','-fPIC','-I'+str(ROOT/'include'),*[str(ROOT/'source_bmw'/n) for n in ('mw_chassis_tail.c','mw_original_rigid_body.c','mw_gekko_math.c')],'-lm','-o',str(so)],check=True)
  lib=C.CDLL(str(so));fn=lib.mw_chassis_jump_step;fn.argtypes=[C.POINTER(JumpState),C.POINTER(JumpInput),C.POINTER(JumpOutput)];fn.restype=C.c_bool
  ref=Reference(dol.read_bytes(),sqrt)
  for i in range(cases):
   x=JumpInput();angle=rng.uniform(-1.4,1.4);c=math.cos(angle);s=math.sin(angle)
   x.body_matrix[:]=[1,0,0,0,0,c,s,0,0,-s,c,0,0,0,0,1]
   if i%7==0:x.body_matrix[:]=[1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1]
   x.linear_velocity[:]=[rng.uniform(-20,20),rng.uniform(-20,20),rng.uniform(-20,20)]
   x.local_angular_velocity[:]=[rng.uniform(-4,4) for _ in range(3)];x.inertia[:]=[rng.uniform(300,2000) for _ in range(3)]
   normal=rng.uniform(-.3,.3);x.ground_plane[:]=[normal,math.sqrt(1-normal*normal),0,-rng.uniform(-1,18)]
   x.mass=rng.uniform(700,3000);x.speed=rng.uniform(0,40);x.seconds=rng.choice([0,1/60,1/30]);x.contact_count=i%5;x.collision_body_present=i%13!=0;x.is_in_ground_contact=i%7==0
   state=JumpState(rng.uniform(0,3),rng.uniform(0,10))
   if i%16==0:
    x.body_matrix[:]=[1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1]
    x.contact_count=0;x.collision_body_present=True;x.is_in_ground_contact=False;x.ground_plane[:]=[0,1,0,-3]
    x.linear_velocity[1]=-1;state=JumpState(2,3)
    x.local_angular_velocity[:]=[0,rng.choice([0,.1,.39999998,.4,1,2,2.1]),0]
   expected_state,expected_commands=ref.jump_apply(state,x)
   for pc in ref.visited:source_paths[hex(pc)]+=1
   out=JumpOutput();assert fn(C.byref(state),C.byref(x),C.byref(out))
   actual_commands=[('wrench',floats(out.force),floats(out.torque))] if out.wrench_present else []
   actual_state=floats([state.jump_time,state.jump_altitude])
   if (actual_state,actual_commands)!=(expected_state,expected_commands):raise AssertionError((i,expected_state.hex(),actual_state.hex(),expected_commands,actual_commands,{n:list(getattr(x,n)) if hasattr(getattr(x,n),'__len__') else getattr(x,n) for n,_ in x._fields_},ref.trace))
   branches['wrench' if out.wrench_present else 'none']+=1
 report={'source_dol_sha256':DOL_SHA256,'complete_original_jump_calls':cases,'float_bit_mismatches':0,'branches':branches,'source_branch_entries':source_paths,'original_graph_points':[[0,0],[.4000000059604645,.15000000596046448],[2,5]],'limitations':['Bounded original numeric stage with physical interface getters and final Resolve command captured','Not complete vehicle trajectories or hardware measurements']}
 output.parent.mkdir(parents=True,exist_ok=True);output.write_text(json.dumps(report,indent=2)+'\n');return report
if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--dol',type=Path,required=True);p.add_argument('--dolphin',type=Path,required=True);p.add_argument('--output',type=Path,required=True);p.add_argument('--cases',type=int,default=4096);a=p.parse_args();print(json.dumps(verify(a.dol,a.dolphin,a.output,a.cases),indent=2))
