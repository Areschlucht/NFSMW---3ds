#!/usr/bin/env python3
"""Compare source WCollider region policy and original ordered barrier builder.
Original inputs remain private; list allocations and cache fills are explicit
boundaries. Cache geometry/admission/order execute unchanged original code.
"""
import argparse,ctypes as C,json,random,struct,subprocess,tempfile
from pathlib import Path
from vehicle_world_cache_reference import Entry,List,ROOT
from vehicle_world_contact_reference import Barrier
from map_recovery_contact_reference import OriginalContactReference
from vehicle_dolphin_frsqrte import DolphinFrsqrteReference
class Region(C.Structure):
 _fields_=[('requested',C.c_float*3),('radius',C.c_float),('last',C.c_float*3),('last_radius',C.c_float),('region',C.c_float*3),('region_radius',C.c_float),('refreshed',C.c_float*3),('initialized',C.c_bool)]
class CachedBarrier(C.Structure):
 _fields_=[('barrier',Barrier),('distance',C.c_float)]
class Ref(OriginalContactReference):
 def __init__(self,raw,est):
  super().__init__(raw,est);self.extra_allowed+=((0x802ed238,0x802ed508),(0x802edc38,0x802edd28),(0x801930e8,0x8019310c),(0x80193154,0x80193200),(0x80193364,0x80193498),(0x802f423c,0x802f4be0),(0x802edf84,0x802ee098),(0x80193498,0x80193534),(0x801928bc,0x801929dc),(0x8030b710,0x8030b8f4),(0x8030cd40,0x8030cd98))
  self.mask=None;self.u.mem_map(0x61000000,0x800000)
 def _hook(self,u,pc,size,data):
  r=self.reg
  if pc in (0x802ed3dc,0x802ed408,0x802ed414,0x802ed4a4):
   if pc==0x802ed4a4:
    self.mask=u.reg_read(r.UC_PPC_REG_4);u.mem_write(0x60002084,struct.pack('>I',1))
   u.reg_write(r.UC_PPC_REG_PC,pc+4);return
  super()._hook(u,pc,size,data)
 def call(self,at,args,seconds):
  self.pair1={};self.instructions=0;u=self.u;r=self.reg;u.mem_write(0x7000f000,bytes(4096))
  for i,v in [(1,0x7000ff00),*[(3+i,v)for i,v in enumerate(args)]]:u.reg_write(r.UC_PPC_REG_0+i,v)
  self.putfloating(1,seconds);u.reg_write(r.UC_PPC_REG_LR,0x6000fff0);u.emu_start(at,0x6000fff0,count=1000000,timeout=2000000)
  if u.reg_read(r.UC_PPC_REG_PC)!=0x6000fff0:raise ValueError('original budget at '+hex(u.reg_read(r.UC_PPC_REG_PC)))
 def region(self,s,p,radius,keep,typ):
  b=bytearray(0x90)
  for name,off in [('requested',4),('last',20),('region',36),('refreshed',52)]:struct.pack_into('>3f',b,off,*getattr(s,name))
  for name,off in [('radius',16),('last_radius',32),('region_radius',48)]:struct.pack_into('>f',b,off,getattr(s,name))
  struct.pack_into('>I',b,132,int(s.initialized));struct.pack_into('>I',b,140,typ);u=self.u;u.mem_write(0x60002000,bytes(b));u.mem_write(0x60003000,struct.pack('>3f',*p));u.mem_write(0x80439024,struct.pack('>I',0x60004000));u.mem_write(0x60004014,struct.pack('>I',1));self.mask=0
  self.call(0x802ed384,[0x60002000,0x60003000,int(keep)],radius)
  out=bytes(u.mem_read(0x60002000,0x90));v=Region()
  for name,off in [('requested',4),('last',20),('region',36),('refreshed',52)]:getattr(v,name)[:]=struct.unpack_from('>3f',out,off)
  for name,off in [('radius',16),('last_radius',32),('region_radius',48)]:setattr(v,name,struct.unpack_from('>f',out,off)[0])
  v.initialized=bool(struct.unpack_from('>I',out,132)[0]);return self.mask,v
 def barriers(self,es,p,radius,mask):
  u=self.u;ptrs=[];at=0x61000000
  for e in es:
   ci=bytearray(C.string_at(e.instance,64));asset=C.string_at(e.asset,e.asset_bytes);struct.pack_into('>H',ci,18,e.flags);struct.pack_into('>I',ci,28,at+64);u.mem_write(at,bytes(ci));u.mem_write(at+64,asset);ptrs.append(at);at=(at+64+len(asset)+15)&~15
  u.mem_write(0x60002000,struct.pack('>2I',mask,0));u.mem_write(0x60003000,struct.pack('>4I',0x61600000,0x61600000,0,0x61700000));u.mem_write(0x60004000,struct.pack('>4I',0x61500000,0x61500000+len(ptrs)*4,0,0));u.mem_write(0x61500000,struct.pack('>'+str(len(ptrs))+'I',*ptrs));u.mem_write(0x60005000,struct.pack('>3f',*p))
  self.call(0x802f423c,[0x60002000,0x60003000,0x60004000,0x60005000],radius)
  start,end=struct.unpack('>2I',u.mem_read(0x60003000,8));return [struct.unpack('>10I',u.mem_read(at,40))for at in range(start,end,40)]
def main():
 ap=argparse.ArgumentParser();ap.add_argument('--dol',type=Path,required=True);ap.add_argument('--world',type=Path,required=True);ap.add_argument('--dolphin-reference',type=Path,required=True);ap.add_argument('--cases',type=int,default=256);ap.add_argument('--output',type=Path,required=True);a=ap.parse_args()
 with tempfile.TemporaryDirectory()as t,DolphinFrsqrteReference(a.dolphin_reference)as est:
  so=Path(t)/'cache.so';subprocess.run(['cc','-std=c11','-Wall','-Wextra','-Werror','-ffp-contract=off','-shared','-fPIC','-Iinclude','source_bmw/mw_world_cache.c','source_bmw/world_collision_runtime.c','source_bmw/world_collision_query.c','source_bmw/mw_gekko_math.c','-lm','-o',str(so)],cwd=ROOT,check=True);lib=C.CDLL(str(so));ref=Ref(a.dol.read_bytes(),est);rng=random.Random(0x2ed384)
  lib.mw_world_cache_region.argtypes=[C.c_void_p,C.c_void_p,C.c_float,C.c_bool,C.c_uint32,C.c_void_p]
  region_errors=[];branches={};s=Region()
  for i in range(a.cases):
   if i%16==0:s=Region()
   p=(C.c_float*3)(*[(rng.uniform(-5000,5000)if i%16==0 else s.last[k])+rng.uniform(-2,2)for k in range(3)]);radius=C.c_float(rng.choice([0,1,3,6,12,25])).value;keep=bool(i%5);typ=rng.choice([4,8,12,16,20,24,28]);expected_mask,expected=ref.region(s,p,radius,keep,typ);actual=Region();got=lib.mw_world_cache_region(C.byref(s),p,radius,keep,typ,C.byref(actual));branches[got]=branches.get(got,0)+1
   if got!=expected_mask or bytes(actual)!=bytes(expected):region_errors.append(dict(case=i,mask=[got,expected_mask],actual=list(struct.unpack('=15f',bytes(actual)[:60])),expected=list(struct.unpack('=15f',bytes(expected)[:60]))))
   s=expected
  world=C.create_string_buffer(128*1024);arena=C.create_string_buffer(8*1024*1024);lib.world_collision_runtime_open.argtypes=[C.c_void_p,C.c_char_p,C.c_void_p,C.c_size_t];assert lib.world_collision_runtime_open(world,bytes(a.world),arena,len(arena))==0
  nwc=a.world.read_bytes();at,count=struct.unpack_from('<I',nwc,20)[0],struct.unpack_from('<I',nwc,12)[0];ids=(C.c_uint16*count)(*[struct.unpack_from('<I',nwc,at+i*12)[0]for i in range(count)]);lib.world_collision_runtime_activate.argtypes=[C.c_void_p,C.c_void_p,C.c_size_t,C.c_void_p];assert lib.world_collision_runtime_activate(world,ids,count,None)==0
  es=(Entry*16384)();n=C.c_size_t();lib.mw_world_cache_instances.argtypes=[C.c_void_p,C.c_void_p,C.c_size_t,C.c_void_p];assert lib.mw_world_cache_instances(world,es,len(es),C.byref(n))==0
  walls=[]
  for e in es[:n.value]:
   ci=C.string_at(e.instance,64);raw=C.string_at(e.asset,e.asset_bytes)
   if struct.unpack_from('>H',raw,4)[0] and not(e.flags&3) and struct.unpack_from('>3f',ci)==(1,0,0)and struct.unpack_from('>3f',ci,32)==(0,0,1):walls.append(e)
  lib.mw_world_cache_barriers.argtypes=[C.c_void_p,C.c_void_p,C.c_float,C.c_uint32,C.c_void_p,C.c_size_t,C.c_void_p];barrier_errors=[];hits=0;out=(CachedBarrier*4096)()
  for i in range(a.cases):
   case_walls=[walls[j]for j in sorted(rng.sample(range(len(walls)),min(24,len(walls))))];e=case_walls[rng.randrange(len(case_walls))];raw=C.string_at(e.asset,e.asset_bytes);ci=C.string_at(e.instance,64);mesh=struct.unpack_from('>H',raw,2)[0];p=(C.c_float*3)(*[struct.unpack_from('>f',raw,16+mesh+4*k)[0]-struct.unpack_from('>f',ci,48+4*k)[0]+rng.uniform(-3,3)for k in range(3)]);radius=C.c_float(rng.choice([0,1,3,6,12,25])).value;mask=rng.choice([0,0,2,0x40,0x80]);arr=(Entry*len(case_walls))(*case_walls);lst=List(arr,len(case_walls),True);n=C.c_size_t();rc=lib.mw_world_cache_barriers(C.byref(lst),p,radius,mask,out,len(out),C.byref(n));assert rc==0,rc;expected=ref.barriers(case_walls,p,radius,mask);got=[]
   for b in out[:n.value]:
    v=b.barrier;got.append(struct.unpack('>10I',struct.pack('>3f2B2x3fIIf',*v.points[0],v.material_index,v.flags,*v.points[1],struct.unpack('>I',struct.pack('>f',v.inverse))[0],v.material,b.distance)))
   expected=[tuple((word&0xffff0000)if j==3 else word for j,word in enumerate(row))for row in expected]
   hits+=len(got)
   if got!=expected:barrier_errors.append(dict(case=i,counts=[len(got),len(expected)],first_actual=got[:2],first_expected=expected[:2]))
  report=dict(cases=a.cases,region_mismatches=len(region_errors),region_first=region_errors[:2],region_branches=branches,barrier_entries=len(walls),barrier_admissions=hits,barrier_mismatches=len(barrier_errors),barrier_first=barrier_errors[:2],scope='Unchanged original Refresh/GetUpdateMask/InRegion/CalcNewRegion with cache mutation calls boundary-supplied; unchanged original GetBarrierList transform/admission/stable insertion; ordered subsets of actual source identity-basis CIs, all groups active; barrier packet padding excluded. Cache capacities preallocated, no allocation-path claim. Bounded Gekko excludes FPSCR/subnormal and exact FMA ties.')
  a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report));lib.world_collision_runtime_close(world)
  if region_errors or barrier_errors:raise SystemExit(1)
if __name__=='__main__':main()
