#!/usr/bin/env python3
"""Complete original OnDriving with source reverse/PID steering/PID gas stages."""
import argparse,ctypes as C,json,math,random,struct,subprocess,tempfile
from pathlib import Path
from vehicle_race_ai_steer_reference import Reference as SteeringReference,State as SteeringState,Input as SteeringInput,Output as SteeringOutput,floats
from vehicle_race_ai_pid_reference import State as GasState
from vehicle_race_ai_reference import Output as Commands,ROOT,real
from vehicle_dolphin_frsqrte import DolphinFrsqrteReference
from vehicle_ppc_reference import DOL_SHA256
class Controls(C.Structure):_fields_=[(n,C.c_float) for n in ('gas','brake','handbrake','steering','steering_vertical')]
class State(C.Structure):_fields_=[('steering',SteeringState),('gas_brake',GasState),('controls',Controls),('reversing_speed',C.c_bool),('steering_behind',C.c_bool)]
class Output(C.Structure):_fields_=[('reverse',Commands),('steering',SteeringOutput),('gas_brake',Commands)]
Shift=C.CFUNCTYPE(C.c_bool,C.c_void_p,C.c_uint32);Query=C.CFUNCTYPE(C.c_bool,C.c_void_p,C.POINTER(C.c_bool),C.POINTER(C.c_uint32))
class Hooks(C.Structure):_fields_=[('shift',Shift),('transmission_state',Query),('context',C.c_void_p)]
class Reference(SteeringReference):
 def __init__(self,raw,sqrt):
  super().__init__(raw,sqrt);self.extra_allowed+=((0x8001e8c4,0x8001e948),(0x80025da4,0x80026158))
 def _hook(self,u,pc,size,data):
  r=self.reg
  if pc in (0x6000f040,0x6000f050):setattr(self.controls,'steering' if pc==0x6000f040 else 'steering_vertical',self.floating(1))
  if pc==0x6000f140 and self.accept_shift:
   self.gear=u.reg_read(r.UC_PPC_REG_4);self.input.is_reversing=self.gear==0
  if 0x6000f150<=pc<0x6000f180:
   kind=(pc-0x6000f150)//16;value=self.floating(1);self.commands.append((kind,0,real(value)));setattr(self.controls,('gas','brake','handbrake')[kind],value)
   if kind==2:u.mem_write(0x6000069c,real(value))
   u.reg_write(r.UC_PPC_REG_PC,u.reg_read(r.UC_PPC_REG_LR));return
  if pc==0x6000f180:
   u.reg_write(r.UC_PPC_REG_3,int(self.staging));u.reg_write(r.UC_PPC_REG_PC,u.reg_read(r.UC_PPC_REG_LR));return
  super()._hook(u,pc,size,data)
 def prepare_world(self,steering_state,x):
  u=self.u;s=self.driver_state;raw=bytearray(132)
  u.mem_write(0x60001014,struct.pack('>I',0x6000ea00))
  for off,address in ((0x78,0x8001dee0),(0x80,0x80026158),(0x88,0x80025da4)):u.mem_write(0x6000ea00+off,struct.pack('>h2xI',0,address))
  u.mem_write(0x6000175c,struct.pack('>I',0x60000a00));u.mem_write(0x60001768,real(s.gas_brake.throttle_brake)+real(s.gas_brake.previous_desired_speed));u.mem_write(0x600010b0,struct.pack('>I',int(s.steering_behind)))
  for k,n in enumerate(('times','integral','derivative')):
   a=getattr(s.gas_brake,n);off=k*40;raw[off:off+4]=bytes([4,4,a.count,a.index]);struct.pack_into('>ffI',raw,off+8,a.total,a.average,0x60000a00+off+20);struct.pack_into('>4f',raw,off+20,*a.data)
  struct.pack_into('>3f',raw,120,s.gas_brake.frequency,s.gas_brake.current_error,s.gas_brake.previous_error);u.mem_write(0x60000a00,bytes(raw))
  for table,off,slot in ((0x6000a000,0x38,21),(0x6000a000,0x40,22),(0x6000a000,0x50,23),(0x60004000,0x48,24)):u.mem_write(table+off,struct.pack('>h2xI',0,0x6000f000+slot*16))
 def driving(self,state,x,gear,staging,accept):
  self.driver_state=state;self.gear=gear;self.staging=staging;self.accept_shift=accept;self.controls=Controls.from_buffer_copy(bytes(state.controls));copy=SteeringInput.from_buffer_copy(bytes(x));copy.is_reversing=gear==0;copy.control_handbrake=state.controls.handbrake
  commands,errors,behind=super().steer(state.steering,copy,entry=0x8001e8c4,reversing_speed=state.reversing_speed);raw=bytes(self.u.mem_read(0x60000a00,132));gas=GasState()
  for k,n in enumerate(('times','integral','derivative')):
   a=getattr(gas,n);off=k*40;a.count=raw[off+2];a.index=raw[off+3];a.total,a.average=struct.unpack_from('>2f',raw,off+8);a.data[:]=struct.unpack_from('>4f',raw,off+20)
  gas.frequency,gas.current_error,gas.previous_error=struct.unpack_from('>3f',raw,120);gas.throttle_brake,gas.previous_desired_speed=struct.unpack('>2f',bytes(self.u.mem_read(0x60001768,8)));reversing=bool(struct.unpack('>I',bytes(self.u.mem_read(0x600010ac,4)))[0])
  return commands,errors,gas,reversing,behind,self.controls,self.gear
def verify(dol,dolphin,output,cases):
 rng=random.Random(0x1e8c4);coverage={'shift_requests':0,'refused_shifts':0,'active':0,'gated':0}
 with tempfile.TemporaryDirectory(prefix='mw-ai-driver-') as tmp,DolphinFrsqrteReference(dolphin) as sqrt:
  so=Path(tmp)/'driver.so';subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-fno-fast-math','-ffp-contract=off','-shared','-fPIC','-I'+str(ROOT/'include'),*[str(ROOT/'source_bmw'/n) for n in ('mw_original_race_ai.c','mw_ai_adaptive_pid.c','mw_gekko_math.c')],'-lm','-o',str(so)],check=True)
  lib=C.CDLL(str(so));init=lib.mw_original_race_ai_driver_init;init.argtypes=[C.POINTER(State),C.c_bool,C.POINTER(Controls),C.c_bool,C.c_bool];init.restype=C.c_bool;fn=lib.mw_original_race_ai_driver_step;fn.argtypes=[C.POINTER(State),C.POINTER(SteeringInput),C.c_bool,C.POINTER(Hooks),C.POINTER(Output)];fn.restype=C.c_bool
  ref=Reference(dol.read_bytes(),sqrt);state=State();gear=2;tick=100
  for i in range(cases):
   if i%128==0:
    controls=Controls();assert init(C.byref(state),False,C.byref(controls),False,False);ref.construct(0,C.c_float(.1).value);ref.write_config(state.steering.adaptive);gear=2
   x=SteeringInput();x.position[:]=[rng.uniform(-300,300),rng.uniform(-3,3),rng.uniform(-300,300)];angle=rng.uniform(-math.pi,math.pi);x.forward[:]=[math.sin(angle),rng.uniform(-.1,.1),math.cos(angle)];target=angle+rng.uniform(-math.pi,math.pi);x.destination[:]=[x.position[0]+math.sin(target)*30,x.position[1],x.position[2]+math.cos(target)*30];x.road_nav_destination[:]=x.destination;x.linear_velocity[:]=[rng.uniform(-20,20),0,rng.uniform(-20,20)];x.speed_xz=rng.choice([0,.5,1,5,10,30]);x.current_speed=rng.uniform(-2,30);x.maximum_steering=.125;x.desired_speed=rng.choice([0,1,10,30]);x.seconds=rng.choice([1/60,1/30]);x.drive_flags=7 if i%13 else 0;x.driver_class=3;x.input_present=i%19!=0;x.suspension_present=x.collision_body_present=True;x.transmission_present=i%23!=0;x.reverse_override=i%29==0;x.road_nav_destination_present=True;tick+=rng.randint(90,140);x.source_tick=tick;staging=i%31==0;accept=i%5!=0
   expected=ref.driving(state,x,gear,staging,accept);external={'gear':gear}
   @Shift
   def shift(_,requested):
    if accept:external['gear']=requested
    return True
   @Query
   def query(_,reverse,current):reverse[0]=external['gear']==0;current[0]=external['gear'];return True
   hooks=Hooks(shift,query,None);o=Output();assert fn(C.byref(state),C.byref(x),staging,C.byref(hooks),C.byref(o));actual=[]
   for group in (o.reverse,o.steering.controls,o.gas_brake):actual.extend((c.kind,c.gear,real(c.value)) for c in group.commands[:group.count])
   commands,errors,gas,reversing,behind,controls,actual_gear=expected
   if actual!=commands or bytes(state.steering.body)!=bytes(errors[0]) or bytes(state.steering.heading)!=bytes(errors[1]) or bytes(state.gas_brake)!=bytes(gas) or state.reversing_speed!=reversing or state.steering_behind!=behind or bytes(state.controls)!=bytes(controls) or external['gear']!=actual_gear:raise AssertionError((i,'driving',commands,actual,'flags',reversing,state.reversing_speed,behind,state.steering_behind))
   ref.compare(state.steering.adaptive,('driving',i));gear=external['gear'];requests=sum(1 for kind,_,_ in commands if kind==4);coverage['shift_requests']+=requests
   if not accept:coverage['refused_shifts']+=requests
   coverage['active' if commands else 'gated']+=1
 report={'source_dol_sha256':DOL_SHA256,'complete_original_on_driving_calls':cases,'persistent_continuation_steps':cases-cases//128,'float_bit_state_or_command_mismatches':0,'coverage':coverage,'limitations':['Actual physical/navigation inputs and real transmission consumer remain explicit boundaries','Reference shift acceptance/refusal is supplied; this does not validate original gearbox policy or physical trajectories','Navigation planning and whole-game AI remain separate stages']}
 output.parent.mkdir(parents=True,exist_ok=True);output.write_text(json.dumps(report,indent=2)+'\n');return report
if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--dol',type=Path,required=True);p.add_argument('--dolphin',type=Path,required=True);p.add_argument('--output',type=Path,required=True);p.add_argument('--cases',type=int,default=4096);a=p.parse_args();print(json.dumps(verify(a.dol,a.dolphin,a.output,a.cases),indent=2))
