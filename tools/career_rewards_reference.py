#!/usr/bin/env python3
"""Compare source marker constructor window/choices/inventory/PRNG with native C.

Original executable bytes never patched. UI focus/animation and car garage
creation are explicit external boundaries; this does not prove a full reward UI.
"""
import argparse
import ctypes as C
import hashlib
import json
from pathlib import Path
import random
import struct
import subprocess
import tempfile
from vehicle_dol import DolImage
from vehicle_ppc_reference import DOL_SHA256
ROOT=Path(__file__).resolve().parents[1]
MGR=0x80473784

class Original:
 def __init__(self,raw):
  from unicorn import Uc,UC_ARCH_PPC,UC_MODE_32,UC_MODE_BIG_ENDIAN,UC_HOOK_CODE
  from unicorn import ppc_const as r
  if hashlib.sha256(raw).hexdigest()!=DOL_SHA256:raise ValueError('Unexpected original USA executable')
  self.im=DolImage(raw);self.r=r;self.u=Uc(UC_ARCH_PPC,UC_MODE_32|UC_MODE_BIG_ENDIAN)
  self.u.mem_map(0x80000000,0x600000)
  for s in self.im.sections:self.u.mem_write(s.address,raw[s.offset:s.offset+s.size])
  self.u.mem_map(0x60000000,0x10000);self.u.mem_map(0x70000000,0x10000);self.mode='';self.stop=set();self.effect=[];self.selected=0
  self.u.hook_add(UC_HOOK_CODE,self.hook)
 def reg(self,n):return self.u.reg_read(self.r.UC_PPC_REG_0+n)
 def ret(self,value=None):
  if value is not None:self.u.reg_write(self.r.UC_PPC_REG_3,value)
  self.u.reg_write(self.r.UC_PPC_REG_PC,self.u.reg_read(self.r.UC_PPC_REG_LR))
 def hook(self,u,pc,size,_):
  if pc in self.stop:u.emu_stop();return
  common=((0x8005ccb8,0x8005ccfc),(0x8005cd64,0x8005cd8c),(0x8017bdd8,0x8017bdf8),(0x803c4cdc,0x803c4d14),(0x803c4d3c,0x803c4d64))
  if any(lo<=pc<hi for lo,hi in common):return
  if self.mode=='prepare' and 0x803c4550<=pc<0x803c4694:return
  if self.mode in ('choose','confirm'):
   if pc==0x803c4c90:self.ret(self.selected);return
   if pc in (0x80130d10,0x80132440,0x801343d0):self.ret();return
   if pc==0x80164f5c:self.effect.append(('car',self.reg(4)));self.ret(0x60005000);return
   if pc==0x80129f10:self.ret(0x60006000);return
   if pc==0x80129f60:self.effect.append(('next',0));self.ret();return
   if (0x803c48fc<=pc<0x803c4bf0 or 0x803c4e04<=pc<0x803c4e58 or 0x8017be3c<=pc<0x8017beb8):return
  if self.mode=='count' and 0x8017c19c<=pc<0x8017c200:return
  if self.mode=='use' and 0x8017beb8<=pc<0x8017bf0c:return
  raise ValueError('Original marker reference escaped '+hex(pc)+' mode '+self.mode)
 def call(self,at,mode,regs,stops=(0x6000fff0,)):
  u=self.u;r=self.r;self.mode=mode;self.stop=set(stops);self.effect=[]
  u.reg_write(r.UC_PPC_REG_1,0x7000fe00);u.reg_write(r.UC_PPC_REG_LR,0x6000fff0)
  for n,v in regs:u.reg_write(r.UC_PPC_REG_0+n,v)
  u.emu_start(at,0x6000fff0,count=100000,timeout=1000000)
  if u.reg_read(r.UC_PPC_REG_PC) not in self.stop:raise ValueError('Original budget/stop')
 def random(self,limit,seed):
  self.u.mem_write(0x60006000,struct.pack('>I',seed));self.call(0x8005ccb8,'random',[(3,limit),(4,0x60006000)])
  return self.reg(3),struct.unpack('>I',bytes(self.u.mem_read(0x60006000,4)))[0]
 def prepare(self,cards,seed):
  self.u.mem_write(0x60001000,bytes(0x300));self.u.mem_write(MGR,bytes(832))
  for i,(kind,value) in enumerate(cards):self.u.mem_write(MGR+756+i*12,struct.pack('>3I',kind,value,0))
  self.u.mem_write(0x80415958,struct.pack('>I',seed))
  self.call(0x803c4550,'prepare',[(31,0x60001000),(24,0x80470000),(29,0x7000fe18),(25,0x7000fe1c),(27,0)],(0x803c4694,))
  count=struct.unpack('>I',bytes(self.u.mem_read(0x6000102c,4)))[0]
  output=[struct.unpack('>3I',bytes(self.u.mem_read(0x60001078+i*12,12))) for i in range(count)]
  return output,struct.unpack('>I',bytes(self.u.mem_read(0x80415958,4)))[0]
 def choose(self,cards,mask,owned,slot,cash):
  self.u.mem_write(0x60000000,bytes(0xf000));self.u.mem_write(MGR,bytes(832));self.u.mem_write(0x8041c484,struct.pack('>I',0x60002000));self.u.mem_write(0x60002020,struct.pack('>I',0x60003000));self.u.mem_write(0x600030f0,struct.pack('>I',cash));self.u.mem_write(0x6000102c,struct.pack('>I',6))
  for i,(kind,value) in enumerate(cards):self.u.mem_write(0x60001078+i*12,struct.pack('>3I',kind,value,(mask>>i)&1))
  self.u.mem_write(MGR,b''.join(struct.pack('>3I',*o) for o in owned));self.selected=slot
  self.call(0x803c48fc,'choose',[(3,0x60001000),(4,0x0c407210),(5,0x60004000)])
  selected=[struct.unpack('>I',bytes(self.u.mem_read(0x60001080+i*12,4)))[0] for i in range(6)]
  resultmask=sum((v!=0)<<i for i,v in enumerate(selected));nextowned=[struct.unpack('>3I',bytes(self.u.mem_read(MGR+i*12,12))) for i in range(63)];nextcash=struct.unpack('>I',bytes(self.u.mem_read(0x600030f0,4)))[0]
  return resultmask,nextowned,nextcash,self.effect
 def count(self,owned,kind,value):
  self.u.mem_write(MGR,b''.join(struct.pack('>3I',*o) for o in owned));self.call(0x8017c19c,'count',[(3,MGR),(4,kind),(5,value)]);return self.reg(3)
 def use(self,owned,kind,value):
  self.u.mem_write(MGR,b''.join(struct.pack('>3I',*o) for o in owned));self.call(0x8017beb8,'use',[(3,MGR),(4,kind),(5,value)]);return [struct.unpack('>3I',bytes(self.u.mem_read(MGR+i*12,12))) for i in range(63)]
 def confirm(self):
  self.u.mem_write(MGR+756,b'\xff'*76);self.call(0x803c48fc,'confirm',[(3,0x60001000),(4,0xe1fde1d1),(5,0x60004000)])
  return bytes(self.u.mem_read(MGR+756,76)),self.effect


def verify(a):
 raw=a.dol.read_bytes();packet=a.pack.read_bytes();source=Original(raw);rng=random.Random(0x51e61)
 shim='''#include "mw_career_rewards.h"
 #include <string.h>
 bool prepare(const void *bytes,size_t size,unsigned bin,unsigned seed,unsigned *values,unsigned *after){MwCareerRewardsPack p;MwCareerRewardState s;MwCareerRewardInventory owned[63]={0};unsigned event;if(!mw_career_rewards_pack_open(&p,bytes,size)||!mw_career_rewards_event(&p,bin,&event)||!mw_career_rewards_prepare(&s,&p,1,bin,event,true,1,2,seed,owned))return false;for(unsigned i=0;i<6;i++){values[i*2]=s.cards[i].type;values[i*2+1]=s.cards[i].value;}*after=s.prng_after;return true;}
 bool choose(const void *bytes,size_t size,unsigned bin,unsigned seed,unsigned mask,const unsigned *inventory,unsigned slot,unsigned *out,unsigned *cash){MwCareerRewardsPack p;MwCareerRewardState s,n;MwCareerRewardCommand c;MwCareerRewardInventory owned[63];unsigned event;for(unsigned i=0;i<63;i++)owned[i]=(MwCareerRewardInventory){inventory[i*3],inventory[i*3+1],inventory[i*3+2]};if(!mw_career_rewards_pack_open(&p,bytes,size)||!mw_career_rewards_event(&p,bin,&event)||!mw_career_rewards_prepare(&s,&p,1,bin,event,true,1,2,seed,owned))return false;s.selected_mask=mask;bool ok=mw_career_rewards_choose(&s,&p,slot,&n,&c);if(!ok){n=s;memset(&c,0,sizeof(c));}out[0]=n.selected_mask;out[1]=c.effect;out[2]=c.value;for(unsigned i=0;i<63;i++){out[3+i*3]=n.owned[i].type;out[4+i*3]=n.owned[i].value;out[5+i*3]=n.owned[i].usable;}if(c.effect==MW_REWARD_EFFECT_CASH)*cash+=c.value;return ok;}
 unsigned count(const unsigned *values,unsigned type,unsigned value){MwCareerRewardState s={0};for(unsigned i=0;i<63;i++)s.owned[i]=(MwCareerRewardInventory){values[i*3],values[i*3+1],values[i*3+2]};return mw_career_rewards_inventory_count(&s,type,value);}
 bool use(unsigned *values,unsigned type,unsigned value){MwCareerRewardState s={0};for(unsigned i=0;i<63;i++)s.owned[i]=(MwCareerRewardInventory){values[i*3],values[i*3+1],values[i*3+2]};bool ok=mw_career_rewards_inventory_use(&s,type,value);for(unsigned i=0;i<63;i++){values[i*3]=s.owned[i].type;values[i*3+1]=s.owned[i].value;values[i*3+2]=s.owned[i].usable;}return ok;}
'''
 with tempfile.TemporaryDirectory() as directory:
  d=Path(directory);(d/'shim.c').write_text(shim);lib=d/'rewards.so'
  subprocess.run(['cc','-shared','-fPIC','-O2','-std=c11','-Wall','-Wextra','-Werror','-I'+str(ROOT/'include'),str(d/'shim.c'),str(ROOT/'source_bmw/mw_career_rewards.c'),'-o',str(lib)],check=True)
  c=C.CDLL(str(lib));c.prepare.argtypes=[C.c_void_p,C.c_size_t,C.c_uint,C.c_uint,C.POINTER(C.c_uint),C.POINTER(C.c_uint)];c.prepare.restype=C.c_bool;c.choose.argtypes=[C.c_void_p,C.c_size_t,C.c_uint,C.c_uint,C.c_uint,C.POINTER(C.c_uint),C.c_uint,C.POINTER(C.c_uint),C.POINTER(C.c_uint)];c.choose.restype=C.c_bool;c.count.argtypes=[C.POINTER(C.c_uint),C.c_uint,C.c_uint];c.count.restype=C.c_uint;c.use.argtypes=[C.POINTER(C.c_uint),C.c_uint,C.c_uint];c.use.restype=C.c_bool;c.mw_career_rewards_random.argtypes=[C.c_uint,C.POINTER(C.c_uint),C.POINTER(C.c_uint)];c.mw_career_rewards_random.restype=C.c_bool
  buffer=C.create_string_buffer(packet);prngcases=preparecases=choicecases=inventorycases=0
  for i in range(a.cases*16):
   limit=rng.choice([0,1,2,3,63,0xffffffff,rng.randrange(1,0x80000000)]);seed=rng.randrange(1<<32);v=C.c_uint();s=C.c_uint(seed);assert c.mw_career_rewards_random(limit,C.byref(s),C.byref(v))
   if (v.value,s.value)!=source.random(limit,seed):raise ValueError('Source PRNG mismatch')
   prngcases+=1
  for bin in range(2,16):
   row=192+(bin-2)*832;original_cards=[struct.unpack_from('<6I',packet,row+660+i*24)[1:3] for i in range(6)]
   for i in range(a.cases):
    seed=rng.randrange(1<<32);want,after=source.prepare(original_cards,seed);values=(C.c_uint*12)();native_after=C.c_uint()
    if not c.prepare(buffer,len(packet),bin,seed,values,C.byref(native_after)) or list(values)!=[v for row in want for v in row[:2]] or after!=native_after.value:raise ValueError(('Original constructor ordering/RNG mismatch',bin,i,want,list(values),after,native_after.value))
    preparecases+=1
    cards=[row[:2] for row in want]
    mask=rng.choice([0,1<<rng.randrange(6),(1<<rng.randrange(6))|(1<<rng.randrange(6))]);slot=rng.randrange(6);cash=rng.choice([0,1000,0xffffffff]);owned=[]
    for j in range(63):
     typ=rng.randrange(22) if i%4 else 1+rng.randrange(21);owned.append((typ,rng.randrange(4),rng.randrange(2) if typ else 0))
    expected_mask,expected_owned,expected_cash,effects=source.choose(cards,mask,owned,slot,cash)
    inv=(C.c_uint*189)(*[v for row in owned for v in row]);out=(C.c_uint*192)();native_cash=C.c_uint(cash);ok=c.choose(buffer,len(packet),bin,seed,mask,inv,slot,out,C.byref(native_cash));native_owned=[tuple(out[3+j*3:6+j*3]) for j in range(63)]
    if out[0]!=expected_mask or native_owned!=expected_owned or native_cash.value!=expected_cash or bool(ok)!=(expected_mask!=mask):raise ValueError(('Original choice mismatch',bin,i,mask,slot,expected_mask,out[0],expected_cash,native_cash.value))
    if effects!=([('car',out[2])] if out[1]==3 else []):raise ValueError('Original pink slip command differs')
    choicecases+=1
  for i in range(a.cases*16):
   owned=[]
   for j in range(63):
    typ=rng.randrange(22);owned.append((typ,rng.randrange(4),rng.randrange(2) if typ else 0))
   typ=rng.randrange(1,22);value=rng.randrange(4);values=(C.c_uint*189)(*[v for row in owned for v in row])
   if c.count(values,typ,value)!=source.count(owned,typ,value):raise ValueError('Original marker count mismatch')
   expected=source.use(owned,typ,value);ok=c.use(values,typ,value);actual=[tuple(values[j*3:j*3+3]) for j in range(63)]
   if actual!=expected or bool(ok)!=(actual!=owned):raise ValueError('Original marker consume mismatch')
   inventorycases+=2
 if source.confirm()!=(bytes(76),[('next',0)]):raise ValueError('Original accepted confirmation differs')
 report={'schema':1,'dol_sha256':DOL_SHA256,'packet_sha256':hashlib.sha256(packet).hexdigest(),'original_prng_calls':prngcases,'original_constructor_windows':preparecases,'original_selection_notifications':choicecases,'original_inventory_calls':inventorycases,'original_confirmation_notifications':1,'mismatches':0,'boundaries':['Actual source UI focus/animation are external interfaces','AwardRivalCar ownership/preset application is captured command, not replaced with base car','Constructor numeric window803C4550..4694 only; remaining actual frontend/GPU consumers external','Temporary offer records supplied from verified first-win source AwardArray'],'code_windows':[{'address':hex(at),'bytes':size,'sha256':hashlib.sha256(source.im.read(at,size)).hexdigest()} for at,size in [(0x8005ccb8,68),(0x803c4550,324),(0x803c48fc,756),(0x8017be78,64),(0x8017c19c,100),(0x8017beb8,84)]]}
 a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
if __name__=='__main__':
 p=argparse.ArgumentParser();p.add_argument('--dol',type=Path,required=True);p.add_argument('--pack',type=Path,required=True);p.add_argument('--output',type=Path,required=True);p.add_argument('--cases',type=int,default=64);verify(p.parse_args())
