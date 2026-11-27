#!/usr/bin/env python3
"""Actual AIVehicle.SetGoal reaction selection with source Attrib/getter inputs."""
import argparse,ctypes as C,json,random,struct,subprocess,tempfile
from pathlib import Path
from vehicle_object_react_reference import Ref,ROOT
from vehicle_dolphin_frsqrte import DolphinFrsqrteReference
class Goal(C.Structure):_fields_=[('goal',C.c_uint32),('reaction',C.c_uint32)]
class Bindings(C.Structure):_fields_=[('ai',C.c_uint32),('default',C.c_uint32),('count',C.c_uint32),('present',C.c_bool),('goals',Goal*8)]
class BindingReference(Ref):
 def __init__(self,*args):super().__init__(*args);self.extra_allowed+=((0x8001d704,0x8001d93c),)
 def _hook(self,u,pc,size,data):
  r=self.reg;ret=None
  if pc==0x8003d1f0:ret=0
  elif pc==0x6000a000:ret=0x60006000
  elif pc==0x6000a100:ret=self.driver
  elif pc==0x6000a200:ret=0x60009000
  elif pc==0x8019480c:ret=0x60006100
  elif pc==0x80056c20:ret=u.reg_read(r.UC_PPC_REG_3)
  elif pc==0x8005865c:ret=self.bindings.count
  elif pc in [0x800584c8,0x80056ab0]:ret=u.reg_read(r.UC_PPC_REG_3)
  elif pc==0x8005691c:
   at=u.reg_read(r.UC_PPC_REG_3);u.mem_write(at,struct.pack('>5I',0,0,0x6000a800,0,0));self.selected=0;ret=at
  elif pc==0x801e9c48:ret=0x6000a900
  elif pc==0x80057250:
   key=u.reg_read(r.UC_PPC_REG_4);index=u.reg_read(r.UC_PPC_REG_5)
   if key==0x489212da:ret=0x6000b000+index*16
   elif key==0x75a2bcd7:ret=0x6000c000 if self.bindings.present else 0
   else:raise ValueError(('Unknown source reaction field',hex(key)))
  elif pc==0x800571d8:
   at=u.reg_read(r.UC_PPC_REG_3);ref=u.reg_read(r.UC_PPC_REG_4);cls,key,pointer=struct.unpack('>3I',u.mem_read(ref,12));self.selected=key;u.mem_write(at+4,struct.pack('>I',key));ret=at
  elif pc==0x6000a300:self.published=self.selected;ret=0
  if ret is not None:u.reg_write(r.UC_PPC_REG_3,ret);u.reg_write(r.UC_PPC_REG_PC,u.reg_read(r.UC_PPC_REG_LR));return
  super()._hook(u,pc,size,data)
 def choose(self,b,old,new,driver):
  self.bindings=b;self.driver=driver;self.published=None;self.selected=0;u=self.u
  owner=bytearray(0x100);struct.pack_into('>I',owner,0x54,0x60008000);struct.pack_into('>I',owner,0x38,0x60006000);struct.pack_into('>I',owner,0xcc,old);u.mem_write(0x60004000,bytes(owner));u.mem_write(0x60005000,struct.pack('>I',new))
  for at,entries in [(0x60008000,[(0x18,-0x50,0x6000a000),(0x130,-0x50,0x6000a200)]),(0x60008200,[(0xb8,0,0x6000a100)]),(0x60008400,[(0x38,0,0x6000a300)])]:
   raw=bytearray(0x200)
   for off,adj,fn in entries:struct.pack_into('>II',raw,off,(adj&65535)<<16,fn)
   u.mem_write(at,bytes(raw))
  u.mem_write(0x60006000,struct.pack('>II',0,0x60008200));u.mem_write(0x60006100,struct.pack('>II',0,0x60008400));u.mem_write(0x6000a800,bytes(96));u.mem_write(0x6000a900,bytes(96));u.mem_write(0x6000c000,struct.pack('>3I',0xb32682f1,b.default,0))
  for i,g in enumerate(b.goals[:b.count]):u.mem_write(0x6000b000+i*16,struct.pack('>4I',g.goal,0xb32682f1,g.reaction,0))
  self.call(0x8001d704,[0x60004000,0x60005000]);return self.published

def main():
 ap=argparse.ArgumentParser();ap.add_argument('--dol',type=Path,required=True);ap.add_argument('--dolphin-reference',type=Path,required=True);ap.add_argument('--bindings',type=Path,required=True);ap.add_argument('--output',type=Path,required=True);args=ap.parse_args()
 with tempfile.TemporaryDirectory()as t,DolphinFrsqrteReference(args.dolphin_reference)as est:
  so=Path(t)/'reactions.so';subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-shared','-fPIC','-Iinclude','source_bmw/mw_body_object_reactions.c','-o',str(so)],cwd=ROOT,check=True);lib=C.CDLL(str(so));lib.mw_body_object_reaction_bindings_open.argtypes=[C.POINTER(Bindings),C.c_void_p,C.c_size_t];fn=lib.mw_body_object_select_reactions;fn.argtypes=[C.POINTER(Bindings),C.c_uint32,C.c_uint32,C.c_uint32,C.POINTER(C.c_uint32)];ref=BindingReference(args.dol.read_bytes(),est);errors=[];cases=0;profiles=0
  for path in sorted(args.bindings.glob('*.nrb')):
   raw=path.read_bytes();buf=C.create_string_buffer(raw);b=Bindings();assert lib.mw_body_object_reaction_bindings_open(C.byref(b),buf,len(raw));profiles+=1
   goals=[0,0x08d0d8a7,0x492916a2,0xb79fdfd7,0xdeadbeef]+[g.goal for g in b.goals[:b.count]]
   for goal in goals:
    for driver in range(8):
     for old in [goal,goal^0x12345678]:
      expected=ref.choose(b,old,goal,driver);out=C.c_uint32(0xfedcba98);got=fn(C.byref(b),old,goal,driver,C.byref(out));actual=out.value if got==1 else None;cases+=1
      if got<0 or actual!=expected:errors.append(dict(profile=path.name,old=f'{old:08x}',goal=f'{goal:08x}',driver=driver,got=actual,expected=expected))
  report=dict(actual_ai_profiles=profiles,cases=cases,mismatches=len(errors),first=errors[:3],scope='Unchanged complete AIVehicle.SetGoal8001D704 reaction-key selection; source driver getter, goal factory and Attrib ownership APIs explicit boundaries. Checks unchanged goal, driver1..3, ordered goal overrides and source fallback/empty references. Not full goal behavior creation or AI lifecycle.')
  args.output.parent.mkdir(parents=True,exist_ok=True);args.output.write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
  if errors:raise SystemExit(1)
if __name__=='__main__':main()
