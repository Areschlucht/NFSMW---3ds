#!/usr/bin/env python3
"""Original seek-ahead scheduler/filters with explicit world-nav boundaries."""
import argparse,ctypes as C,json,random,struct,subprocess,tempfile
from pathlib import Path
from map_recovery_contact_reference import OriginalContactReference
from vehicle_dolphin_frsqrte import DolphinFrsqrteReference
from vehicle_ppc_reference import DOL_SHA256
ROOT=Path(__file__).resolve().parents[1]
def floats(v):return struct.pack('>'+str(len(v))+'f',*v)
class State(C.Structure):_fields_=[('last_update',C.c_float),('position',C.c_float*3)]
class Input(C.Structure):_fields_=[('source_clock',C.c_float),('world_velocity',C.c_float*3),('current_segment_flags',C.c_uint16)]+[(n,C.c_bool) for n in ('perpetrator_is_racing','source_racer_filter_enabled','pursuit_present','pursuit_is_jerk')]
class Config(C.Structure):_fields_=[('lane_type',C.c_uint32),('path_type',C.c_uint32),('race_filter',C.c_bool),('cop_filter',C.c_bool)]
Update=C.CFUNCTYPE(C.c_bool,C.c_void_p);Clone=C.CFUNCTYPE(C.c_bool,C.c_void_p,C.POINTER(Config),C.POINTER(C.c_bool));Set=C.CFUNCTYPE(C.c_bool,C.c_void_p,C.c_uint32);Advance=C.CFUNCTYPE(C.c_bool,C.c_void_p,C.c_float,C.POINTER(C.c_float),C.c_float,C.POINTER(C.c_float));Destroy=C.CFUNCTYPE(None,C.c_void_p)
class Hooks(C.Structure):_fields_=[('update_roads',Update),('construct_clone_current',Clone),('set_path_type',Set),('set_nav_type',Set),('advance',Advance),('destroy_clone',Destroy),('context',C.c_void_p)]
class Reference(OriginalContactReference):
 def __init__(self,raw,sqrt):super().__init__(raw,sqrt);self.extra_allowed=((0x800221ac,0x80022448),(0x802faf00,0x802faf08),(0x801933d8,0x80193458))
 def _hook(self,u,pc,size,data):
  r=self.reg;x=self.input
  if pc==0x80021a28:self.events.append(('roads',))
  elif pc==0x802782fc:self.putfloating(1,x.source_clock)
  elif pc==0x8019480c:u.reg_write(r.UC_PPC_REG_3,0x60003000)
  elif pc==0x802fac8c:
   self.nav=u.reg_read(r.UC_PPC_REG_3);u.mem_write(self.nav,bytes(752))
  elif pc==0x803012fc:u.mem_write(self.nav+0x4c,struct.pack('>I',int(self.valid)))
  elif pc==0x802faf00:
   config=bytes(u.mem_read(self.nav,752));self.events.append(('clone',struct.unpack_from('>I',config,0x8c)[0],bool(struct.unpack_from('>I',config,0x50)[0]),bool(struct.unpack_from('>I',config,0x58)[0])));self.events.append(('path',u.reg_read(r.UC_PPC_REG_4)));return super()._hook(u,pc,size,data)
  elif pc==0x80022328:self.events.append(('nav',struct.unpack('>I',bytes(u.mem_read(self.nav+0x84,4)))[0]));return super()._hook(u,pc,size,data)
  elif pc==0x802fdc90:
   self.events.append(('advance',floats([self.floating(1)]),bytes(u.mem_read(u.reg_read(r.UC_PPC_REG_4),12)),floats([self.floating(2)])));u.mem_write(self.nav+0xa4,floats(self.result))
  elif pc==0x802fad20:self.events.append(('destroy',))
  elif 0x6000f000<=pc<0x6000f060:
   slot=(pc-0x6000f000)//16
   if slot in (0,3):u.reg_write(r.UC_PPC_REG_3,int(x.perpetrator_is_racing if slot==0 else x.pursuit_is_jerk))
   elif slot in (1,2):u.reg_write(r.UC_PPC_REG_3,0x60004000 if slot==1 else 0x60005000)
   elif slot==4:u.mem_write(u.reg_read(r.UC_PPC_REG_4),floats(x.world_velocity))
  else:return super()._hook(u,pc,size,data)
  u.reg_write(r.UC_PPC_REG_PC,u.reg_read(r.UC_PPC_REG_LR))
 def apply(self,state,x,valid,result):
  self.input=x;self.valid=valid;self.result=result;self.events=[];self.pair1={};self.instructions=0;u=self.u;r=self.reg
  owner=bytearray(1876);struct.pack_into('>I',owner,0x38,0x60000800);struct.pack_into('>I',owner,0x54,0x60002000);struct.pack_into('>I',owner,0xc4,0x60006000 if x.pursuit_present else 0);struct.pack_into('>f',owner,0x11c,state.last_update);owner[0x120:0x12c]=floats(state.position);u.mem_write(0x60001000,bytes(owner));u.mem_write(0x60000800,struct.pack('>I',0))
  for obj,vt in ((0x60003000,0x60003100),(0x60005000,0x60005100),(0x60006000,0x60006100)):u.mem_write(obj,struct.pack('>II',0,vt))
  for table,off,slot in ((0x60003100,0x50,0),(0x60002000,0x170,1),(0x60002000,0x10,2),(0x60006100,0x250,3),(0x60005100,0xd8,4)):u.mem_write(table+off,struct.pack('>h2xI',0,0x6000f000+slot*16))
  u.mem_write(0x80438fd4,struct.pack('>I',0x60007000));u.mem_write(0x6000700a,struct.pack('>H',x.current_segment_flags));u.mem_write(0x804ffef4,struct.pack('>I',int(x.source_racer_filter_enabled)));u.mem_write(0x7000f000,bytes(4096))
  for reg,v in ((r.UC_PPC_REG_1,0x7000ff00),(r.UC_PPC_REG_3,0x60001000),(r.UC_PPC_REG_LR,0x6000fff0)):u.reg_write(reg,v)
  u.emu_start(0x800221ac,0x6000fff0,count=50000,timeout=500000)
  if u.reg_read(r.UC_PPC_REG_PC)!=0x6000fff0:raise ValueError('Seek reference budget exhausted')
  return bytes(u.mem_read(0x6000111c,16)),self.events
def verify(dol,dolphin,output,cases):
 rng=random.Random(0x221ac);counts={'cached':0,'invalid_nav':0,'refreshed':0}
 with tempfile.TemporaryDirectory(prefix='mw-ai-seek-') as tmp,DolphinFrsqrteReference(dolphin) as sqrt:
  so=Path(tmp)/'ai.so';subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-fno-fast-math','-ffp-contract=off','-shared','-fPIC','-I'+str(ROOT/'include'),*[str(ROOT/'source_bmw'/n) for n in ('mw_original_race_ai.c','mw_ai_adaptive_pid.c','mw_gekko_math.c')],'-lm','-o',str(so)],check=True)
  lib=C.CDLL(str(so));fn=lib.mw_original_race_ai_seek;fn.argtypes=[C.POINTER(State),C.POINTER(Input),C.POINTER(Hooks),C.POINTER(C.c_bool)];fn.restype=C.c_bool;ref=Reference(dol.read_bytes(),sqrt)
  for i in range(cases):
   state=State(rng.uniform(0,20),(C.c_float*3)(*[rng.uniform(-200,200) for _ in range(3)]));x=Input();x.source_clock=state.last_update+rng.choice([-.1,0,.32999998,.33,.3300001,1]);x.world_velocity[:]=[rng.uniform(-100,100) for _ in range(3)];x.current_segment_flags=i%64;x.perpetrator_is_racing=i%3==0;x.source_racer_filter_enabled=i%5==0;x.pursuit_present=i%2==0;x.pursuit_is_jerk=i%7==0;valid=i%11!=0;result=[C.c_float(rng.uniform(-1000,1000)).value for _ in range(3)];expected,source_events=ref.apply(state,x,valid,result);events=[]
   @Update
   def update(_):events.append(('roads',));return True
   @Clone
   def clone(_,cfg,out):events.append(('clone',cfg.contents.lane_type,cfg.contents.race_filter,cfg.contents.cop_filter));out[0]=valid;return True
   @Set
   def path(_,value):events.append(('path',value));return True
   @Set
   def nav(_,value):events.append(('nav',value));return True
   @Advance
   def advance(_,distance,direction,seconds,position):
    events.append(('advance',floats([distance]),floats(direction[:3]),floats([seconds])))
    for axis in range(3):position[axis]=result[axis]
    return True
   @Destroy
   def destroy(_):events.append(('destroy',))
   hooks=Hooks(update,clone,path,nav,advance,destroy,None);refreshed=C.c_bool();assert fn(C.byref(state),C.byref(x),C.byref(hooks),C.byref(refreshed));actual=floats([state.last_update,*state.position])
   if actual!=expected or events!=source_events:raise AssertionError((i,expected.hex(),actual.hex(),source_events,events))
   counts['refreshed' if refreshed.value else 'cached' if len(events)==1 else 'invalid_nav']+=1
 report={'source_dol_sha256':DOL_SHA256,'complete_original_seek_ahead_calls':cases,'state_float_or_world_command_mismatches':0,'coverage':counts,'limitations':['Original world road update/nav construction/clone/advance/destruction are explicit external boundaries; successful native providers must implement real stages','This checks original scheduler/filter/lookahead production, not a completed road route/lane/cookie-trail/occlusion implementation']}
 output.parent.mkdir(parents=True,exist_ok=True);output.write_text(json.dumps(report,indent=2)+'\n');return report
if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--dol',type=Path,required=True);p.add_argument('--dolphin',type=Path,required=True);p.add_argument('--output',type=Path,required=True);p.add_argument('--cases',type=int,default=4096);a=p.parse_args();print(json.dumps(verify(a.dol,a.dolphin,a.output,a.cases),indent=2))
