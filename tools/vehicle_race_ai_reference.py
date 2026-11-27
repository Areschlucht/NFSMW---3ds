#!/usr/bin/env python3
"""Unchanged original AIVehicle controls and AISteer target-speed comparisons.

Actual interface getter results are explicit inputs. Original control/gear
commands are captured in order. Does not emulate race planning or invent a
route/speed producer and does not establish whole-AI or vehicle parity.
"""
import argparse,ctypes as C,hashlib,json,random,struct,subprocess,tempfile
from pathlib import Path
from map_recovery_contact_reference import OriginalContactReference
from vehicle_ppc_reference import DOL_SHA256
ROOT=Path(__file__).resolve().parents[1]
def real(x):return struct.pack('>f',x)
class Input(C.Structure):
 _fields_=[(n,C.c_uint32) for n in ('drive_flags','driver_class','current_gear')]+[(n,C.c_float) for n in ('desired_speed','current_speed')]+[(n,C.c_bool) for n in ('input_present','transmission_present','is_reversing','in_shock','reversing_speed','steering_behind')]
class Command(C.Structure):_fields_=[('kind',C.c_uint32),('gear',C.c_uint32),('value',C.c_float)]
class Output(C.Structure):_fields_=[('count',C.c_uint32),('commands',Command*7)]
class Reference(OriginalContactReference):
 def __init__(self,raw):
  if hashlib.sha256(raw).hexdigest()!=DOL_SHA256:raise ValueError('Unexpected source executable')
  super().__init__(raw,None);self.extra_allowed=((0x8001e4e4,0x8001e8c4),(0x8002c314,0x8002c3c0))
 def _hook(self,u,pc,size,data):
  if 0x6000f000<=pc<0x6000f0c0:
   slot=(pc-0x6000f000)//16;r=self.reg;x=self.input
   if slot<4:self.commands.append((slot,0,real(self.floating(1))))
   elif slot==4:u.reg_write(r.UC_PPC_REG_3,0x6000a000)
   elif slot in (5,6,9,10):u.reg_write(r.UC_PPC_REG_3,{5:int(x.is_reversing),6:x.current_gear,9:x.driver_class,10:int(x.in_shock)}[slot])
   elif slot==7:self.commands.append((4,u.reg_read(r.UC_PPC_REG_4),real(0)))
   elif slot==8:u.reg_write(r.UC_PPC_REG_3,0x60008000)
   elif slot==11:self.putfloating(1,x.current_speed)
   u.reg_write(r.UC_PPC_REG_PC,u.reg_read(r.UC_PPC_REG_LR));return
  super()._hook(u,pc,size,data)
 def run(self,entry):
  self.pair1={};self.instructions=0;u=self.u;r=self.reg;u.mem_write(0x7000f000,bytes(4096))
  for reg,v in ((r.UC_PPC_REG_1,0x7000ff00),(r.UC_PPC_REG_3,0x60001000),(r.UC_PPC_REG_LR,0x6000fff0)):u.reg_write(reg,v)
  u.emu_start(entry,0x6000fff0,count=30000,timeout=500000)
  if u.reg_read(r.UC_PPC_REG_PC)!=0x6000fff0:raise ValueError('Source AI budget exceeded')
 def gas_brake(self,x):
  self.input=x;self.commands=[];u=self.u;owner=bytearray(0x1000)
  for off,v in ((0x54,0x60003000),(0xd4,x.drive_flags),(0xe8,0x60004000 if x.input_present else 0),(0xdc,0x60006000 if x.transmission_present else 0),(0xac,int(x.reversing_speed)),(0xb0,int(x.steering_behind))):struct.pack_into('>I',owner,off,v)
  struct.pack_into('>f',owner,0x84,x.desired_speed);u.mem_write(0x60001000,bytes(owner))
  for obj,table in ((0x60004000,0x60005000),(0x60006000,0x60007000),(0x60008000,0x60009000)):u.mem_write(obj,struct.pack('>II',0,table))
  for table,off,slot in ((0x60005000,0x38,0),(0x60005000,0x40,1),(0x60005000,0x50,2),(0x60005000,0x60,3),(0x60005000,0x18,4),(0x60007000,0x30,5),(0x60007000,0x10,6),(0x60007000,0x20,7),(0x60003000,0x18,8),(0x60009000,0xb8,9),(0x60009000,0xf8,10),(0x60009000,0x128,11)):u.mem_write(table+off,struct.pack('>h2xI',0,0x6000f000+slot*16))
  self.run(0x8001e4e4);return self.commands
 def target_speed(self,error,speed):
  self.putfloating(1,error);self.putfloating(2,speed);self.run(0x8002c314);return real(self.floating(1))
def verify(dol,output,cases):
 rng=random.Random(0x1e4e4);counts={'gated':0,'shift':0,'gas':0,'brake':0,'handbrake':0}
 with tempfile.TemporaryDirectory(prefix='mw-ai-') as tmp:
  so=Path(tmp)/'ai.so';subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-fno-fast-math','-ffp-contract=off','-shared','-fPIC','-I'+str(ROOT/'include'),str(ROOT/'source_bmw/mw_original_race_ai.c'),str(ROOT/'source_bmw/mw_ai_adaptive_pid.c'),str(ROOT/'source_bmw/mw_gekko_math.c'),'-lm','-o',str(so)],check=True)
  lib=C.CDLL(str(so));fn=lib.mw_original_race_ai_gas_brake;fn.argtypes=[C.POINTER(Input),C.POINTER(Output)];fn.restype=C.c_bool
  target=lib.mw_original_race_ai_target_speed;target.argtypes=[C.c_float,C.c_float,C.POINTER(C.c_float)];target.restype=C.c_bool
  ref=Reference(dol.read_bytes())
  for i in range(cases):
   x=Input();x.drive_flags=i%4;x.driver_class=i%5;x.current_gear=i%10
   x.input_present=i%17!=0;x.transmission_present=i%11!=0;x.is_reversing=bool(i%3);x.in_shock=i%7==0;x.reversing_speed=bool(i%2);x.steering_behind=bool((i//2)%2)
   x.desired_speed=rng.choice([0,.49999997,.5,1,4.9999995,5,10,20,30,rng.uniform(-10,60)])
   x.current_speed=rng.choice([-1.0000001,-1,0,1,1.0000001,x.desired_speed+2.5,x.desired_speed+2.500001,rng.uniform(-10,60)])
   o=Output();assert fn(C.byref(x),C.byref(o));expected=ref.gas_brake(x);actual=[(c.kind,c.gear,real(c.value)) for c in o.commands[:o.count]]
   if expected!=actual:raise AssertionError(('controls',i,expected,actual,{n:getattr(x,n) for n,_ in x._fields_}))
   if not actual:counts['gated']+=1
   for kind,gear,value in actual:
    if kind==4:counts['shift']+=1
    elif kind<3 and value==real(1):counts[['gas','brake','handbrake'][kind]]+=1
   error=C.c_float(rng.choice([0,-.0000001,.0000001,rng.uniform(-100,100)])).value;speed=C.c_float(rng.uniform(-10,80)).value;v=C.c_float()
   assert target(error,speed,C.byref(v));expected=ref.target_speed(error,speed)
   if real(v.value)!=expected:raise AssertionError(('target speed',i,error,speed,expected.hex(),real(v.value).hex()))
 report={'source_dol_sha256':DOL_SHA256,'complete_original_gas_brake_calls':cases,'complete_original_target_speed_calls':cases,'float_bit_or_command_mismatches':0,'command_coverage':counts,'limitations':['Actual owner/interface outputs supplied explicitly; original control and gear commands captured in order','Race desired-path and potential-speed producers not implemented by these bounded stages','Not whole race-AI or complete vehicle trajectory parity']}
 output.parent.mkdir(parents=True,exist_ok=True);output.write_text(json.dumps(report,indent=2)+'\n');return report
if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--dol',type=Path,required=True);p.add_argument('--output',type=Path,required=True);p.add_argument('--cases',type=int,default=4096);a=p.parse_args();print(json.dumps(verify(a.dol,a.output,a.cases),indent=2))
