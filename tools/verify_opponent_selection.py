#!/usr/bin/env python3
"""Compare native opponent selection against complete original source functions.
Uses actual generated source performance cache. No original code is shipped.
"""
import argparse,ctypes as C,json,random,struct,subprocess,tempfile
from pathlib import Path
from build_opponent_performance import SourcePerformanceReference,VehicleAttributes
from unicorn.ppc_const import *

class Reference(SourcePerformanceReference):
 def __init__(self,raw,db,cache):
  super().__init__(raw,db);self.extra_allowed+=((0x802272c4,0x802273e8),(0x801c1d1c,0x801c22cc),(0x8005cc90,0x8005cd8c),(0x801fb3d0,0x801fb440))
  self.cache=cache;self.seed_input=0;self.replay=False
  for i,entry in enumerate(cache):
   key=int(entry['key'],16);row=db.find('pvehicle',key);ptr=0x63004000+i*64;self.by_collection[ptr]=row;self.collection_address[row['class_key'],key]=ptr
  u=self.u;sentinel=0x643f0000;nodes=[0x64200000+i*64 for i in range(len(cache))];chain=[sentinel,*nodes,sentinel]
  u.mem_write(sentinel,struct.pack('>3I',nodes[0],nodes[-1],0))
  for i,entry in enumerate(cache):
   data=struct.pack('>3f3f3fII',*entry['stats'],*entry['stock'],*entry['maximum'],int(entry['key'],16),1)
   u.mem_write(nodes[i],struct.pack('>2I',chain[i+2],chain[i])+data)
  u.mem_write(0x80484e60,struct.pack('>2I',0,sentinel))
 def _hook(self,u,pc,size,data):
  if pc==0x801d2de8:
   vector=u.reg_read(UC_PPC_REG_3);n=u.reg_read(UC_PPC_REG_4);ptr=self.alloc_next;self.alloc_next=(ptr+n*4+15)&~15
   u.mem_write(vector,struct.pack('>4I',ptr,ptr,0,ptr+n*4));self.ret();return
  if pc==0x8020132c:self.ret(self.replay);return
  if pc in (0x8005c414,0x80200ddc):self.ret(self.seed_input);return
  if pc==0x80200ee0:self.ret();return
  return super()._hook(u,pc,size,data)
 def seed(self,value,replay):
  self.seed_input=value;self.replay=replay;self.call(0x801fb3d0)
  return struct.unpack('>I',bytes(self.u.mem_read(0x80415958,4)))[0]
 def select(self,performance,seed):
  self.alloc_next=0x64000000;self.maximum=False
  u=self.u;sentinel=0x60003000;u.mem_write(sentinel,struct.pack('>3I',sentinel,sentinel,0));u.mem_write(0x60002000,struct.pack('>2I',0,sentinel));u.mem_write(0x60001000,struct.pack('>3f',*performance));u.mem_write(0x80415958,struct.pack('>I',seed))
  u.reg_write(UC_PPC_REG_5,0x60001000);self.call(0x801c1d1c,0x60002000,2,count=100000)
  head=struct.unpack('>I',bytes(u.mem_read(sentinel,4)))[0];keys=[]
  while head!=sentinel:
   keys.append(struct.unpack('>I',bytes(u.mem_read(head+8,4)))[0]);head=struct.unpack('>I',bytes(u.mem_read(head,4)))[0]
   if len(keys)>2:raise ValueError('Original unique-opponent bound exceeded')
  return keys,struct.unpack('>I',bytes(u.mem_read(0x80415958,4)))[0]

def run(a):
 db=VehicleAttributes(a.attributes.read_bytes());manifest=json.loads(a.manifest.read_text());ref=Reference(a.dol.read_bytes(),db,manifest['cache']);root=Path(__file__).resolve().parents[1]
 shim='''#include "mw_opponent_selection.h"
 __attribute__((visibility("default"))) int choose(const void*p,size_t n,const float f[3],unsigned *seed,unsigned out[2],unsigned *count){MwOpponentPool pool;if(!mw_opponent_pool_open(&pool,p,n))return -1;MwOpponentCandidate selected[2];if(!mw_opponent_select(&pool,f,seed,selected,count))return 0;for(unsigned i=0;i<*count;i++)out[i]=selected[i].physical_key;return 1;}
 __attribute__((visibility("default"))) unsigned seed_mode(unsigned input,int replay){return replay?mw_opponent_seed_reset(input):mw_opponent_seed_from_ticker(input);}
 '''
 with tempfile.TemporaryDirectory() as td:
  work=Path(td);(work/'shim.c').write_text(shim);lib=work/'selector.so'
  subprocess.run(['cc','-shared','-fPIC','-fvisibility=hidden','-ffunction-sections','-fdata-sections','-std=c11','-O2','-Wall','-Wextra','-Werror','-ffp-contract=off','-I'+str(root/'include'),str(work/'shim.c'),str(root/'source_bmw/mw_opponent_selection.c'),'-Wl,--gc-sections','-lm','-o',str(lib)],check=True)
  native=C.CDLL(str(lib));native.choose.argtypes=[C.c_void_p,C.c_size_t,C.POINTER(C.c_float),C.POINTER(C.c_uint),C.POINTER(C.c_uint),C.POINTER(C.c_uint)];native.seed_mode.argtypes=[C.c_uint,C.c_int];native.seed_mode.restype=C.c_uint
  blob=a.pool.read_bytes();data=C.create_string_buffer(blob);rng=random.Random(0x5eed15);cases=0
  for value in [0,1,0xffffffff,0x12345678,*[rng.getrandbits(32) for _ in range(128)]]:
   for replay in (False,True):
    actual=native.seed_mode(value,replay);want=ref.seed(value,replay)
    if actual!=want:raise ValueError(('Original startup seed differs',value,replay,actual,want))
    cases+=1
  selectors=0
  performances=[row['stock'] for row in manifest['cache']]+[[0,0,0],[1,1,1],[-1,-1,-1]]
  performances += [[rng.uniform(-.3,1.2) for _ in range(3)] for _ in range(a.cases)]
  for ratings in performances:
   ratings=[C.c_float(v).value for v in ratings];seed=rng.getrandbits(32);wanted,next_seed=ref.select(ratings,seed)
   state=C.c_uint(seed);keys=(C.c_uint*2)();count=C.c_uint(999)
   ok=native.choose(data,len(blob),(C.c_float*3)(*ratings),C.byref(state),keys,C.byref(count))
   if (ok!=bool(wanted) or (wanted and (list(keys)[:count.value]!=wanted or state.value!=next_seed)) or (not wanted and state.value!=seed)):
    raise ValueError(('Original selector differs',ratings,hex(seed),wanted,hex(next_seed),ok,list(keys),count.value,hex(state.value)))
   selectors+=1
 report={'schema':1,'startup_seed_cases':cases,'complete_original_selector_cases':selectors,'mismatches':0,'source_sha256':manifest['source_sha256'],'limits':['Original attribute/allocator interfaces and source cache supplied explicitly','Stock/maximum cache endpoints; intermediate upgrade ratings require their original providers','Shared original RNG call order from unrelated systems is not established by this selector comparison']}
 a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__)
 for n in ['attributes','dol','manifest','pool','output']:p.add_argument('--'+n,type=Path,required=True)
 p.add_argument('--cases',type=int,default=256);run(p.parse_args())
