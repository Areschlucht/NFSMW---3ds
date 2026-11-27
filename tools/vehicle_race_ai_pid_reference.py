#!/usr/bin/env python3
"""Complete original racecar PID gas/brake and persistent history comparison."""
import argparse,ctypes as C,json,random,struct,subprocess,tempfile
from pathlib import Path
from vehicle_race_ai_reference import Reference as BaseReference,Input,Output,real,ROOT
from vehicle_ppc_reference import DOL_SHA256
class Average(C.Structure):_fields_=[('data',C.c_float*4),('total',C.c_float),('average',C.c_float),('count',C.c_uint32),('index',C.c_uint32)]
class State(C.Structure):_fields_=[(n,Average) for n in ('times','integral','derivative')]+[(n,C.c_float) for n in ('frequency','current_error','previous_error','throttle_brake','previous_desired_speed')]
class PidInput(C.Structure):_fields_=[('controls',Input),('seconds',C.c_float),('is_staging',C.c_bool)]
class Reference(BaseReference):
 def __init__(self,raw):
  super().__init__(raw);self.extra_allowed+=((0x80025da4,0x80026158),(0x802099cc,0x80209a74),(0x802094b4,0x80209558))
 def _hook(self,u,pc,size,data):
  if pc in (0x6000f0c0,0x6000f0d0):
   u.reg_write(self.reg.UC_PPC_REG_3,self.input.drive_flags if pc==0x6000f0c0 else int(self.pid_input.is_staging));u.reg_write(self.reg.UC_PPC_REG_PC,u.reg_read(self.reg.UC_PPC_REG_LR));return
  super()._hook(u,pc,size,data)
 def run(self,entry):
  u=self.u;s=self.pid_state;x=self.pid_input
  u.mem_write(0x6000175c,struct.pack('>I',0x6000b000));u.mem_write(0x60001768,real(s.throttle_brake)+real(s.previous_desired_speed))
  for off,obj,slot in ((0x38,0x60003000,12),(0x48,0x60009000,13)):u.mem_write(obj+off,struct.pack('>h2xI',0,0x6000f000+slot*16))
  raw=bytearray(132)
  for k,name in enumerate(('times','integral','derivative')):
   a=getattr(s,name);off=k*40;raw[off:off+4]=bytes([4,4,a.count,a.index]);struct.pack_into('>ffI',raw,off+8,a.total,a.average,0x6000b200+k*32)
   u.mem_write(0x6000b200+k*32,struct.pack('>4f',*a.data))
  struct.pack_into('>3f',raw,120,s.frequency,s.current_error,s.previous_error);u.mem_write(0x6000b000,bytes(raw))
  self.putfloating(1,x.seconds);super().run(0x80025da4)
 def pid(self,state,x):
  self.pid_state=state;self.pid_input=x;commands=super().gas_brake(x.controls);raw=bytes(self.u.mem_read(0x6000b000,132));out=State()
  for k,name in enumerate(('times','integral','derivative')):
   a=getattr(out,name);off=k*40;a.count=raw[off+2];a.index=raw[off+3];a.total,a.average=struct.unpack_from('>2f',raw,off+8);a.data[:]=struct.unpack('>4f',bytes(self.u.mem_read(0x6000b200+k*32,16)))
  out.frequency,out.current_error,out.previous_error=struct.unpack_from('>3f',raw,120);out.throttle_brake,out.previous_desired_speed=struct.unpack('>2f',bytes(self.u.mem_read(0x60001768,8)))
  return out,commands
def verify(dol,output,cases):
 rng=random.Random(0x25da4);coverage={'gated':0,'staging':0,'behind':0,'pid_updates':0}
 with tempfile.TemporaryDirectory(prefix='mw-ai-pid-') as tmp:
  so=Path(tmp)/'ai.so';subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-fno-fast-math','-ffp-contract=off','-shared','-fPIC','-I'+str(ROOT/'include'),str(ROOT/'source_bmw/mw_original_race_ai.c'),str(ROOT/'source_bmw/mw_ai_adaptive_pid.c'),str(ROOT/'source_bmw/mw_gekko_math.c'),'-lm','-o',str(so)],check=True)
  lib=C.CDLL(str(so));fn=lib.mw_original_race_ai_pid_gas_brake;fn.argtypes=[C.POINTER(State),C.POINTER(PidInput),C.POINTER(Output)];fn.restype=C.c_bool;init=lib.mw_original_race_ai_pid_init;init.argtypes=[C.POINTER(State)];init.restype=C.c_bool
  ref=Reference(dol.read_bytes());state=State();assert init(C.byref(state))
  for i in range(cases):
   if i%128==0:assert init(C.byref(state))
   x=PidInput();c=x.controls;c.drive_flags=3 if i%5 else 0;c.driver_class=3;c.current_gear=i%10;c.input_present=i%17!=0;c.transmission_present=i%11!=0;c.is_reversing=i%7==0;c.in_shock=i%13==0;c.reversing_speed=i%9==0;c.steering_behind=i%19==0
   c.desired_speed=rng.choice([0,.49999997,.5,1,5,10,20,30,rng.uniform(-10,60)]);c.current_speed=rng.choice([-1.0000001,-1,0,1,1.0000001,rng.uniform(-10,60)]);x.seconds=rng.choice([1/60,1/30,.1]);x.is_staging=i%23==0
   expected,expected_commands=ref.pid(state,x);o=Output();assert fn(C.byref(state),C.byref(x),C.byref(o));actual=[(cmd.kind,cmd.gear,real(cmd.value)) for cmd in o.commands[:o.count]]
   if bytes(state)!=bytes(expected) or actual!=expected_commands:
    differences={n:(bytes(getattr(state,n)).hex(),bytes(getattr(expected,n)).hex()) if isinstance(getattr(state,n),Average) else (getattr(state,n),getattr(expected,n)) for n,_ in state._fields_ if (bytes(getattr(state,n))!=bytes(getattr(expected,n)) if isinstance(getattr(state,n),Average) else real(getattr(state,n))!=real(getattr(expected,n)))}
    raise AssertionError((i,differences,expected_commands,actual))
   kind='gated' if not o.count else 'staging' if x.is_staging else 'behind' if not c.reversing_speed and c.steering_behind else 'pid_updates';coverage[kind]+=1
 report={'source_dol_sha256':DOL_SHA256,'complete_original_pid_gas_brake_calls':cases,'persistent_continuation_steps':cases-cases//128,'float_bit_or_command_mismatches':0,'coverage':coverage,'constructor_values':{'velocity_error_samples':4,'frequency':30,'throttle_brake':0,'previous_desired_speed':0},'owner_selection':'AIVehicleRacecar source vtable inherits OnSteering80026158 and OnGasBrake80025DA4 from AIVehiclePid','limitations':['Original route/desired-speed and steering producers still separately required','Physical getters and original final control commands are explicit reference boundaries','Not complete race-AI or vehicle trajectories']}
 output.parent.mkdir(parents=True,exist_ok=True);output.write_text(json.dumps(report,indent=2)+'\n');return report
if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--dol',type=Path,required=True);p.add_argument('--output',type=Path,required=True);p.add_argument('--cases',type=int,default=4096);a=p.parse_args();print(json.dumps(verify(a.dol,a.output,a.cases),indent=2))
