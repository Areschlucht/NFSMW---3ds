#!/usr/bin/env python3
"""Compare source immutable WGrid traversal/admission to uploaded executable.
No original executable/level bytes are bundled. The runtime test loads actual
NWC packages and actual raw L2RA CARP. Dynamic WGrid linked lists are excluded;
original static node/instance/dedup/sphere code executes unchanged.
"""
import argparse,ctypes as C,json,random,struct,subprocess,tempfile
from pathlib import Path
from nfs_rockport import chunks
from map_recovery_contact_reference import OriginalContactReference
ROOT=Path(__file__).resolve().parents[1]
class Entry(C.Structure):
 _fields_=[('instance',C.c_void_p),('asset',C.c_void_p),('asset_bytes',C.c_size_t),('ci',C.c_uint32),('ca',C.c_uint32),('order',C.c_uint32),('section',C.c_uint16),('collision',C.c_uint16),('asset_index',C.c_uint16),('flags',C.c_uint16),('group',C.c_uint16),('index',C.c_uint16)]
class Grid(C.Structure):
 _fields_=[('data',C.c_void_p),('bytes',C.c_size_t),('offsets',C.POINTER(C.c_uint32)),('rows',C.c_uint32),('columns',C.c_uint32),('x',C.c_float),('z',C.c_float),('inverse',C.c_float)]
class List(C.Structure):
 _fields_=[('entries',C.POINTER(Entry)),('count',C.c_size_t),('original_order',C.c_bool)]
class LookupSlot(C.Structure):
 _fields_=[('source_id',C.c_uint32),('candidate_index',C.c_uint32)]
class Lookup(C.Structure):
 _fields_=[('candidates',C.POINTER(Entry)),('candidate_count',C.c_size_t),('slots',C.POINTER(LookupSlot)),('slot_count',C.c_size_t)]
class Ref(OriginalContactReference):
 def __init__(self,raw,carp,entries):
  super().__init__(raw,None)
  self.extra_allowed+=((0x802f5c9c,0x802f5ff8),(0x802f1db0,0x802f21e0),(0x802ee8bc,0x802ee90c),(0x802ef270,0x802ef280),(0x802ede4c,0x802edf84),(0x801933b4,0x801933d8))
  u=self.u;u.mem_map(0x61000000,0x400000);u.mem_map(0x62000000,0x200000)
  u.mem_write(0x61000000,carp)
  grid=80+struct.unpack_from('>I',carp,92)[0];g=bytearray(carp[grid:grid+36]);struct.pack_into('>I',g,32,0x61100000);u.mem_write(0x61200000,bytes(g));u.mem_write(0x80438f74,struct.pack('>I',0x61200000))
  at=64+struct.unpack_from('>I',carp,76)[0]
  for _ in range(struct.unpack_from('>I',carp,72)[0]):
   q=carp[at:at+20];idx=struct.unpack_from('>H',q,4)[0];u.mem_write(0x61100000+idx*4,struct.pack('>I',0x61000000+at));at+=20+4*sum(q[8:12])
  u.mem_write(0x80438f68,struct.pack('>I',0x61300000));u.mem_write(0x80438f58,struct.pack('>I',0x61310000));u.mem_write(0x8043604c,b'\1'*8192)
  self.ptrids={};packages={}
  for e in entries:packages.setdefault(e.collision,[]).append(e)
  at=0x62000000
  for pack,es in packages.items():
   es.sort(key=lambda e:e.index);obj=0x61320000+pack*16;u.mem_write(0x61300000+pack*4,struct.pack('>I',obj));u.mem_write(obj+8,struct.pack('>I',at))
   for e in es:
    raw=bytearray(C.string_at(e.instance,64));struct.pack_into('>H',raw,18,e.flags);struct.pack_into('>I',raw,28,0x60010000)
    ptr=at+e.index*64;u.mem_write(ptr,bytes(raw));self.ptrids[ptr]=e.collision<<16|e.index
   at+=64*(max(e.index for e in es)+1)
 def run(self,c,radius,mask):
  self.instructions=0;self.pair1={};u=self.u;r=self.reg
  u.mem_write(0x60000000,struct.pack('>II',mask,3));u.mem_write(0x60000100,struct.pack('>3f',*c));u.mem_write(0x60000200,struct.pack('>4I',0x60001000,512,0,0));u.mem_write(0x60000300,struct.pack('>3I',0x60002000,0x60002000,0x6000e000))
  for i,v in [(1,0x7000ff00),(3,0x61200000),(4,0x60000100),(5,0x60000200)]:u.reg_write(r.UC_PPC_REG_0+i,v)
  self.putfloating(1,radius);u.reg_write(r.UC_PPC_REG_LR,0x6000fff0);u.emu_start(0x802f5c9c,0x6000fff0,count=200000,timeout=300000)
  if u.reg_read(r.UC_PPC_REG_PC)!=0x6000fff0:raise ValueError('node budget')
  for i,v in [(1,0x7000ff00),(3,0x60000000),(4,0x60000200),(5,0x60000300),(6,0x60000100),(7,0)]:u.reg_write(r.UC_PPC_REG_0+i,v)
  self.putfloating(1,radius);u.reg_write(r.UC_PPC_REG_LR,0x6000fff0);u.emu_start(0x802f1db0,0x6000fff0,count=2000000,timeout=3000000)
  if u.reg_read(r.UC_PPC_REG_PC)!=0x6000fff0:raise ValueError('instance budget')
  begin,end,_=struct.unpack('>3I',u.mem_read(0x60000300,12));return [self.ptrids[x[0]] for x in struct.iter_unpack('>I',u.mem_read(begin,end-begin))]
def main():
 ap=argparse.ArgumentParser();ap.add_argument('--dol',type=Path,required=True);ap.add_argument('--l2ra',type=Path,required=True);ap.add_argument('--world',type=Path,required=True);ap.add_argument('--cases',type=int,default=100);ap.add_argument('--output',type=Path,required=True);a=ap.parse_args()
 raw=a.l2ra.read_bytes();carp=next(raw[(s+15)&~15:e] for k,s,e in chunks(raw) if k==0x3b800)
 with tempfile.TemporaryDirectory() as t:
  so=Path(t)/'cache.so';subprocess.run(['cc','-std=c11','-Wall','-Wextra','-Werror','-ffp-contract=off','-shared','-fPIC','-Iinclude','source_bmw/mw_world_cache.c','source_bmw/world_collision_runtime.c','source_bmw/world_collision_query.c','source_bmw/mw_gekko_math.c','-lm','-o',str(so)],cwd=ROOT,check=True);lib=C.CDLL(str(so))
  world=C.create_string_buffer(128*1024);arena=C.create_string_buffer(8*1024*1024)
  lib.world_collision_runtime_open.argtypes=[C.c_void_p,C.c_char_p,C.c_void_p,C.c_size_t];assert lib.world_collision_runtime_open(world,bytes(a.world),arena,len(arena))==0
  nwc=a.world.read_bytes();at,count=struct.unpack_from('<I',nwc,20)[0],struct.unpack_from('<I',nwc,12)[0];ids=(C.c_uint16*count)(*[struct.unpack_from('<I',nwc,at+i*12)[0] for i in range(count)])
  lib.world_collision_runtime_activate.argtypes=[C.c_void_p,C.c_void_p,C.c_size_t,C.c_void_p];assert lib.world_collision_runtime_activate(world,ids,count,None)==0
  entries=(Entry*16384)();n=C.c_size_t();lib.mw_world_cache_instances.argtypes=[C.c_void_p,C.c_void_p,C.c_size_t,C.c_void_p];assert lib.mw_world_cache_instances(world,entries,len(entries),C.byref(n))==0
  data=C.create_string_buffer(carp);offsets=(C.c_uint32*65536)();g=Grid();lib.mw_world_grid_open.argtypes=[C.c_void_p,C.c_size_t,C.c_void_p,C.c_size_t,C.c_void_p];assert lib.mw_world_grid_open(data,len(carp),offsets,len(offsets),C.byref(g))==0
  lib.mw_world_grid_instances.argtypes=[C.c_void_p,C.c_void_p,C.c_size_t,C.c_void_p,C.c_float,C.c_uint32,C.c_void_p,C.c_size_t,C.c_void_p]
  lookup_slots=(LookupSlot*16384)();lookup=Lookup()
  lib.mw_world_cache_lookup_build.argtypes=[C.c_void_p,C.c_size_t,C.c_void_p,C.c_size_t,C.c_void_p]
  assert lib.mw_world_cache_lookup_build(entries,n.value,lookup_slots,len(lookup_slots),C.byref(lookup))==0
  lib.mw_world_grid_instances_indexed.argtypes=[C.c_void_p,C.c_void_p,C.c_void_p,C.c_float,C.c_uint32,C.c_void_p,C.c_size_t,C.c_void_p]
  ref=Ref(a.dol.read_bytes(),carp,entries[:n.value]);rng=random.Random(0x2f1db0);out=(Entry*16384)();errors=[];hits=0
  for i in range(a.cases):
   if i<4:c=[-4800-10000*i,0,-1664+10000*i];radius=[0,64,128,2048][i]
   else:
    e=entries[rng.randrange(n.value)];ci=C.string_at(e.instance,64);p=struct.unpack_from('>3f',ci,48);c=[-p[0]+rng.uniform(-100,100),rng.uniform(-100,100),-p[2]+rng.uniform(-100,100)];radius=rng.choice([0,1,4,12,24,64,128,256,2048])
   point=(C.c_float*3)(*c);c=list(point);radius=C.c_float(radius).value;mask=rng.choice([0,0,2,0x40,0x80]);lst=List();rc=lib.mw_world_grid_instances(C.byref(g),entries,n.value,point,radius,mask,out,len(out),C.byref(lst));assert rc==0 and lst.original_order
   got=[out[j].collision<<16|out[j].index for j in range(lst.count)];expected=ref.run(c,radius,mask);hits+=len(got)
   if got!=expected:errors.append(dict(case=i,center=c,radius=radius,mask=mask,got=got,expected=expected))
   indexed=List();rc=lib.mw_world_grid_instances_indexed(C.byref(g),C.byref(lookup),point,radius,mask,out,len(out),C.byref(indexed));assert rc==0 and indexed.original_order
   indexed_got=[out[j].collision<<16|out[j].index for j in range(indexed.count)]
   if indexed_got!=got:errors.append(dict(case=i,indexed=indexed_got,linear=got))
  report=dict(cases=a.cases,indexed_cases=a.cases,entries=n.value,admissions=hits,mismatches=len(errors),first=errors[:3],scope='Actual original static WGrid FindNodes + GetInstanceListGuts. Dynamic linked-list inserts not represented; explicit all-groups-active fixture, not career state. Bounded Gekko model excludes FPSCR/subnormal and exact FMA ties.')
  a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report));lib.world_collision_runtime_close(world)
  if errors:raise SystemExit(1)
if __name__=='__main__':main()
