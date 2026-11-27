#!/usr/bin/env python3
"""Compare original bin recount, boss Lua and next-bin UI with native ledger.
External source getters/actor persistence are explicit fixtures, not gameplay.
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
from career_progression_source import run_lua
from vehicle_dol import DolImage
from vehicle_ppc_reference import DOL_SHA256
ROOT=Path(__file__).resolve().parents[1]

class Original:
 def __init__(self,raw):
  from unicorn import Uc,UC_ARCH_PPC,UC_MODE_32,UC_MODE_BIG_ENDIAN,UC_HOOK_CODE
  from unicorn import ppc_const as r
  if hashlib.sha256(raw).hexdigest()!=DOL_SHA256:raise ValueError('Unexpected original USA executable')
  self.im=DolImage(raw);self.r=r;self.u=Uc(UC_ARCH_PPC,UC_MODE_32|UC_MODE_BIG_ENDIAN)
  self.u.mem_map(0x80000000,0x600000)
  for s in self.im.sections:self.u.mem_write(s.address,raw[s.offset:s.offset+s.size])
  self.u.mem_map(0x60000000,0x10000);self.u.mem_map(0x70000000,0x10000)
  self.mode='';self.keys=[];self.milestones=[];self.traps=[];self.bin=15
  self.u.hook_add(UC_HOOK_CODE,self.hook)
 def ret(self,value=None):
  if value is not None:self.u.reg_write(self.r.UC_PPC_REG_3,value)
  self.u.reg_write(self.r.UC_PPC_REG_PC,self.u.reg_read(self.r.UC_PPC_REG_LR))
 def reg(self,index):return self.u.reg_read(self.r.UC_PPC_REG_0+index)
 def hook(self,u,pc,size,_):
  if pc==0x6000fff0:u.emu_stop();return
  if self.mode=='refresh':
   if pc==0x801a9760:self.ret(self.keys[self.reg(4)]);return
   if pc==0x801a970c:self.ret(len(self.keys));return
   if pc==0x801a4b4c:self.ret(self.scores.get(self.reg(4),0));return
   if pc==0x801a9558:self.ret(self.bin);return
   if pc==0x801afe94:self.ret(0x60007000 if self.milestones else 0);return
   if pc==0x801afec4:
    index=(self.reg(4)-0x60007000)//16+1;self.ret(0x60007000+index*16 if index<len(self.milestones) else 0);return
   if pc==0x801b00c4:self.ret(0x60008000 if self.traps else 0);return
   if pc==0x801b00f4:
    index=(self.reg(4)-0x60008000)//16+1;self.ret(0x60008000+index*16 if index<len(self.traps) else 0);return
   if pc==0x801411d0:
    if self.reg(4)!=4:raise ValueError('Original speedtrap state argument')
    self.ret(int(self.traps[(self.reg(3)-0x60008000)//16]));return
   if (0x801a9b60<=pc<0x801a9cbc or 0x801a9b50<=pc<0x801a9b60 or 0x801a4b8c<=pc<0x801a4bdc):return
  elif self.mode=='next':
   if pc==0x801eb8d0:self.ret(0x60005000);return
   if pc==0x801d7c38:self.next_target=self.reg(4);self.ret(0x60005000);return
   if pc==0x80129f10:self.ret(0x60006000);return
   if pc==0x80129f38:self.flow_start=self.reg(4);self.ret();return
   if pc in (0x801e164c,0x8020bf34):self.ret();return
   if pc==0x8014111c:
    self.u.mem_write(self.reg(3),struct.pack('>I',0));self.ret();return
   if 0x80126f24<=pc<0x80127110:return
  raise ValueError('Original reference escaped '+hex(pc))
 def call(self,at,mode,registers):
  self.mode=mode;u=self.u;r=self.r;u.reg_write(r.UC_PPC_REG_1,0x7000ff00);u.reg_write(r.UC_PPC_REG_LR,0x6000fff0)
  for index,value in registers:u.reg_write(r.UC_PPC_REG_0+index,value)
  u.emu_start(at,0x6000fff0,count=100000,timeout=1000000)
  if u.reg_read(r.UC_PPC_REG_PC)!=0x6000fff0:raise ValueError('Original instruction budget')
 def refresh(self,keys,flags,milestones,traps,bin):
  self.keys=keys;self.milestones=milestones;self.traps=traps;self.bin=bin;self.scores={}
  self.u.mem_write(0x60000000,bytes(0xf000))
  for i,(key,flag) in enumerate(zip(keys,flags)):
   at=0x60006000+i*8;self.scores[key]=at;self.u.mem_write(at+4,struct.pack('>I',flag))
  for i,state in enumerate(milestones):self.u.mem_write(0x60007008+i*16,bytes([state]))
  self.call(0x801a9b60,'refresh',[(3,0x60001000)])
  return struct.unpack('>2H',bytes(self.u.mem_read(0x60001018,4)))[::-1]
 def next(self,bin,career=True,mid=False):
  self.next_target=self.flow_start=None;self.u.mem_write(0x60000000,bytes(0xf000))
  self.u.mem_write(0x8041c484,struct.pack('>I',0x60002000));self.u.mem_write(0x60002020,struct.pack('>I',0x60003000));self.u.mem_write(0x600021c0,struct.pack('>I',0x20000 if career else 0));self.u.mem_write(0x600030ec,bytes([bin]));self.u.mem_write(0x60001030,struct.pack('>I',int(mid)))
  self.call(0x80126f24,'next',[(3,0x60001000),(4,0x406415e3)])
  return self.next_target,self.flow_start


def verify(a):
 raw=a.dol.read_bytes();source=Original(raw);pack=a.pack.read_bytes();scripts=json.loads(a.scripts.read_text());by_name={r['name']:r['prototype']['children'][0] for r in scripts};rng=random.Random(0xcafeb15)
 rows=[]
 for bin in range(1,17):
  row=struct.unpack_from('<12I',pack,128+(bin-1)*48);first,count=row[5:7]
  keys=[struct.unpack_from('<I',pack,128+16*48+(first+i)*8)[0] for i in range(count)]
  rows.append((bin,keys))
 shim='''#include "mw_career_ledger.h"
 unsigned recount(const void *data,size_t bytes,unsigned bin,const unsigned *won,unsigned count,unsigned challenges){MwCareerProgressionPack p;MwCareerLedger s;MwCareerLedgerSummary o;if(!mw_career_progression_open(&p,data,bytes)||!mw_career_ledger_start(&s,&p,1,0,0)||count>256)return ~0u;s.entered_mask=0x7fff;s.current_bin=bin;for(unsigned i=0;i<count;i++)s.won[i]=won[i];s.won_count=count;s.completed_challenges[bin-1]=challenges;return mw_career_ledger_summary(&s,&p,bin,&o)?o.unique_world_wins:~0u;}
'''
 with tempfile.TemporaryDirectory() as directory:
  d=Path(directory);(d/'shim.c').write_text(shim)
  subprocess.run(['cc','-shared','-fPIC','-O2','-std=c11','-Wall','-Wextra','-Werror','-I'+str(ROOT/'include'),str(d/'shim.c'),str(ROOT/'source_bmw/mw_career_ledger.c'),str(ROOT/'source_bmw/mw_career_progression.c'),'-o',str(d/'ledger.so')],check=True)
  c=C.CDLL(str(d/'ledger.so'));c.recount.argtypes=[C.c_void_p,C.c_size_t,C.c_uint,C.POINTER(C.c_uint),C.c_uint,C.c_uint];c.recount.restype=C.c_uint;buffer=C.create_string_buffer(pack);cases=0
  for bin,keys in rows:
   for _ in range(a.cases):
    flags=[rng.randrange(256) for key in keys];milestones=[rng.randrange(6) for _ in range(rng.randrange(16))];traps=[rng.randrange(2) for _ in range(rng.randrange(8))]
    actual=source.refresh(keys,flags,milestones,traps,bin);won=sorted(key for key,flag in zip(keys,flags) if flag&2);challenges=sum(state==4 for state in milestones)+sum(traps)
    if actual!=(len(won),challenges):raise ValueError(('Original recount',bin,actual,won,challenges))
    if bin<=15 and c.recount(buffer,len(pack),bin,(C.c_uint*len(won))(*won),len(won),challenges)!=actual[0]:raise ValueError('Native ledger recount differs')
    cases+=1
 # Execute actual boss script, including its intentionally non-unique counter.
 boss_checks=0
 for count in range(1,7):
  bosses={float(i+1):0x100+i for i in range(count)}
  for placing in (1,2):
   for repeat in (False,True):
    ctx={'NumRivalRaces':float(count),'NumRivalRacesWon':0.0};states=[]
    for i in range(count):
     event=bosses[1.0] if repeat else bosses[float(i+1)]
     run_lua(by_name['stategraph_race_bin_rival_unlocked_handler_notifyraceplacement'],[{'BossRaces':bosses},{'Activity':event,'Placing':float(placing)},ctx],{'ChangeState':states.append})
    want=count if placing==1 else 0
    if ctx['NumRivalRacesWon']!=want or states!=(['done'] if placing==1 else []):raise ValueError('Source boss placement counter differs')
    boss_checks+=1
 next_checks=0
 for bin in range(2,16):
  for career,mid in ((True,False),(False,False),(True,True)):
   target,flow=source.next(bin,career,mid)
   want=(bin-1,1) if career and not mid else (None,None)
   if (target,flow)!=want:raise ValueError(('Original rival UI target',bin,career,mid,target,flow))
   next_checks+=1
 report={'schema':1,'original_refresh_progress_calls':cases,'original_boss_lua_sequences':boss_checks,'original_next_bin_ui_calls':next_checks,'mismatches':0,'repeat_win_policy':'WorldRaces status bit2 counted per source event; boss source placement counter is per qualifying notification; cash one-shot latch is per race instance','dol_sha256':DOL_SHA256,'code_windows':[{'address':hex(at),'bytes':size,'sha256':hashlib.sha256(source.im.read(at,size)).hexdigest()} for at,size in [(0x801a9b60,348),(0x801a4b8c,80),(0x80126f24,492),(0x801d7c38,356),(0x80129f38,736)]]}
 a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
if __name__=='__main__':
 p=argparse.ArgumentParser();p.add_argument('--dol',type=Path,required=True);p.add_argument('--pack',type=Path,required=True);p.add_argument('--scripts',type=Path,required=True);p.add_argument('--output',type=Path,required=True);p.add_argument('--cases',type=int,default=64);verify(p.parse_args())
