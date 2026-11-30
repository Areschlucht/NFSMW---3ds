#!/usr/bin/env python3
"""Original global WWorldPos/height queries using real WGrid/NWC admission."""
import argparse,ctypes as C,json,random,struct,subprocess,tempfile
from pathlib import Path
from vehicle_world_cache_reference import Entry,Grid,List,Lookup,LookupSlot,Ref as GridRef
from verify_source_wheel_world import Position,Face,face_raw,pos_raw
from source_wheel_world_reference import OriginalWheelWorldReference
from vehicle_dolphin_frsqrte import DolphinFrsqrteReference
from vehicle_world_cache_reference import chunks
ROOT=Path(__file__).resolve().parents[1]
class Global(C.Structure):
 _fields_=[('grid',C.POINTER(Grid)),('candidates',C.POINTER(Entry)),('count',C.c_size_t),('scratch',C.POINTER(Entry)),('capacity',C.c_size_t),('unknown',C.c_uint32),('placement',Position),('started',C.c_bool),('lookup',C.POINTER(Lookup))]
class Ref(GridRef):
 def __init__(self,raw,carp,entries,estimate):
  super().__init__(raw,carp,entries);self.sqrt_reference=estimate;self.extra_allowed+=((0x80308044,0x80308560),(0x80308b8c,0x80308f48),(0x802f0db4,0x802f1800),(0x80308a2c,0x80308b8c),(0x80307d1c,0x80308044),(0x802f0818,0x802f0db4),(0x802efb7c,0x802f0364),(0x8019304c,0x80193498),(0x801917d0,0x80191810),(0x80314950,0x80314a3c),(0x802f241c,0x802f2a60),(0x802f5ff8,0x802f6d78),(0x8031da0c,0x8031dd94))
  self.u.mem_map(0x63000000,0x100000);self.u.mem_map(0x64000000,0x1000000)
  byid={e.collision<<16|e.index:e for e in entries};asset_at=0x64000000;assets={};self.idptr={v:k for k,v in self.ptrids.items()}
  for ptr,key in self.ptrids.items():
   e=byid[key]
   if e.asset not in assets:
    assets[e.asset]=asset_at;self.u.mem_write(asset_at,C.string_at(e.asset,e.asset_bytes));asset_at=(asset_at+e.asset_bytes+15)&~15
   self.u.mem_write(ptr+28,struct.pack('>I',assets[e.asset]))
 def _hook(self,u,pc,size,data):
  r=self.reg
  # Original segment overflow clears its temporary node vector before the
  # unchanged point fallback; only allocator ownership release is external.
  if pc in (0x802f6924,0x802f6b04,0x802f6ce4):
   u.reg_write(r.UC_PPC_REG_PC,{0x802f6924:0x802f694c,0x802f6b04:0x802f6b2c,0x802f6ce4:0x802f6d0c}[pc]);return
  if pc==0x802f6d24:
   v=u.reg_read(r.UC_PPC_REG_5);u.mem_write(v,struct.pack('>4I',0x60001000,512,0,0))
  if pc==0x802f1004:self.used_fallback=True
  if pc in (0x802f1420,0x802f17c4):u.reg_write(r.UC_PPC_REG_PC,pc+4);return
  if pc in (0x80308248,0x802f1314):
   v=u.reg_read(r.UC_PPC_REG_3);u.mem_write(v,struct.pack('>4I',0x63000000,0x63000000,0,0x63010000));u.reg_write(r.UC_PPC_REG_PC,pc+4);return
  if pc==0x802f1328:
   v=u.reg_read(r.UC_PPC_REG_4);start=0x63000000;u.mem_write(start,struct.pack('>'+str(len(self.segment_ids))+'I',*[self.idptr[x]for x in self.segment_ids]));u.mem_write(v,struct.pack('>4I',start,start+4*len(self.segment_ids),0,start+0x10000));u.reg_write(r.UC_PPC_REG_PC,pc+4);return
  if pc==0x80308274:
   point=struct.unpack('>3f',u.mem_read(u.reg_read(r.UC_PPC_REG_5),12))
   if list(point)!=self.point:raise ValueError(('original actual global query differs',point,self.point))
   v=u.reg_read(r.UC_PPC_REG_4);start=0x63000000;u.mem_write(start,struct.pack('>'+str(len(self.ids))+'I',*[self.idptr[x]for x in self.ids]));u.mem_write(v,struct.pack('>4I',start,start+4*len(self.ids),0,start+0x10000));u.reg_write(r.UC_PPC_REG_PC,pc+4);return
  if pc==0x803082b0:u.reg_write(r.UC_PPC_REG_PC,pc+4);return
  return super()._hook(u,pc,size,data)
 def segment(self,point,to=None,mask=0,mode=3):
  self.instructions=0;self.pair1={};u=self.u;r=self.reg;u.reg_write(r.UC_PPC_REG_13,0x80506dc0);u.reg_write(r.UC_PPC_REG_2,0x80516dc0)
  start=list((C.c_float*3)(*point[:3])) if to is not None else list((C.c_float*3)(point[0],C.c_float(point[1]-2).value,point[2]));end=list((C.c_float*3)(*to[:3])) if to is not None else list((C.c_float*3)(point[0],C.c_float(point[1]+1000).value,point[2]))
  u.mem_write(0x60000000,struct.pack('>II',mask,mode));u.mem_write(0x60000100,struct.pack('>8f',*start,1,*end,1));u.mem_write(0x60000200,struct.pack('>4I',0x60001000,512,0,0));u.mem_write(0x60000300,struct.pack('>3I',0x60002000,0x60002000,0x6000e000))
  for n,v in [(1,0x7000ff00),(3,0x61200000),(4,0x60000100),(5,0x60000200)]:u.reg_write(r.UC_PPC_REG_0+n,v)
  u.reg_write(r.UC_PPC_REG_LR,0x6000fff0);u.emu_start(0x802f5ff8,0x6000fff0,count=300000,timeout=2000000)
  if u.reg_read(r.UC_PPC_REG_PC)!=0x6000fff0:raise ValueError('Original segment nodes budget')
  for n,v in [(1,0x7000ff00),(3,0x60000000),(4,0x60000200),(5,0x60000300),(6,0x60000100)]:u.reg_write(r.UC_PPC_REG_0+n,v)
  u.reg_write(r.UC_PPC_REG_LR,0x6000fff0);u.emu_start(0x802f241c,0x6000fff0,count=300000,timeout=2000000)
  if u.reg_read(r.UC_PPC_REG_PC)!=0x6000fff0:raise ValueError('Original segment admission budget')
  begin,end,_=struct.unpack('>3I',u.mem_read(0x60000300,12));return [self.ptrids[x[0]]for x in struct.iter_unpack('>I',u.mem_read(begin,end-begin))]
 def prepare(self,p,offset):
  self.point=list((C.c_float*3)(p[0],C.c_float(p[1]+offset).value,p[2]));self.ids=super().run(self.point,0,0)
 def find(self,state,point,cache,plane=None,keep=False):
  self.prepare(point,struct.unpack_from('>f',state,52)[0]);self.instructions=0;self.pair1={};u=self.u;r=self.reg;u.mem_write(0x63020000,state);u.mem_write(0x63021000,struct.pack('>3f',*point));u.mem_write(0x63022000,plane or bytes(16));u.mem_write(0x80496a68,struct.pack('>I',0x5a0a54bd));u.mem_write(0x7000e000,bytes(8192))
  for reg,value in [(1,0x7000ff00),(3,0x63020000),(4,0x63021000),(5,0x63022000 if plane is not None else int(cache)),(6,int(cache)),(7,0),(8,int(keep))]:u.reg_write(r.UC_PPC_REG_0+reg,value)
  start=0x80308b8c if plane is not None else 0x80308080;u.reg_write(r.UC_PPC_REG_LR,0x6000fff0);u.emu_start(start,0x6000fff0,count=600000,timeout=3000000)
  if u.reg_read(r.UC_PPC_REG_PC)!=0x6000fff0:raise ValueError('Original global query budget')
  return bytes(u.mem_read(0x63020000,60)),bytes(u.mem_read(0x63022000,16)),u.reg_read(r.UC_PPC_REG_3)
 def height(self,point,rigorous=False):
  self.used_fallback=False
  self.segment_ids=self.segment(point)if rigorous else []
  self.prepare(point,C.c_float(.025).value);self.instructions=0;self.pair1={};u=self.u;r=self.reg;u.mem_write(0x63021000,struct.pack('>3f',*point));u.mem_write(0x63022000,struct.pack('>f',123456));u.mem_write(0x63023000,struct.pack('>3f',123,456,789));u.mem_write(0x7000e000,bytes(8192))
  for reg,value in [(1,0x7000ff00),(3,0x60000000),(4,0x63021000),(5,0x63022000),(6,0x63023000)]:u.reg_write(r.UC_PPC_REG_0+reg,value)
  u.reg_write(r.UC_PPC_REG_LR,0x6000fff0);u.emu_start(0x802f0fdc if rigorous else 0x802f0db4,0x6000fff0,count=600000,timeout=3000000)
  if u.reg_read(r.UC_PPC_REG_PC)!=0x6000fff0:raise ValueError('Original global height budget')
  return u.reg_read(r.UC_PPC_REG_3),bytes(u.mem_read(0x63022000,4)),bytes(u.mem_read(0x63023000,12))
def meaningful(raw):return raw[:12]+raw[16:28]+raw[32:46]+raw[48:]
def main():
 ap=argparse.ArgumentParser();ap.add_argument('--dol',type=Path,required=True);ap.add_argument('--l2ra',type=Path,required=True);ap.add_argument('--world',type=Path,required=True);ap.add_argument('--dolphin-reference',type=Path,required=True);ap.add_argument('--cases',type=int,default=128);ap.add_argument('--output',type=Path,required=True);a=ap.parse_args()
 with tempfile.TemporaryDirectory()as t,DolphinFrsqrteReference(a.dolphin_reference)as estimate:
  files=['mw_world_position_global','mw_world_cache','mw_wheel_world','world_collision_runtime','world_collision_query','mw_gekko_math','mw_physics_contact_frame'];so=Path(t)/'global.so';subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-ffp-contract=off','-shared','-fPIC','-Iinclude',*[f'source_bmw/{x}.c'for x in files],'-lm','-o',str(so)],cwd=ROOT,check=True);lib=C.CDLL(str(so));world=C.create_string_buffer(128*1024);arena=C.create_string_buffer(8*1024*1024)
  lib.world_collision_runtime_open.argtypes=[C.c_void_p,C.c_char_p,C.c_void_p,C.c_size_t];assert lib.world_collision_runtime_open(world,bytes(a.world),arena,len(arena))==0;nwc=a.world.read_bytes();at,count=struct.unpack_from('<I',nwc,20)[0],struct.unpack_from('<I',nwc,12)[0];ids=(C.c_uint16*count)(*[struct.unpack_from('<I',nwc,at+i*12)[0]for i in range(count)]);lib.world_collision_runtime_activate.argtypes=[C.c_void_p,C.c_void_p,C.c_size_t,C.c_void_p];assert lib.world_collision_runtime_activate(world,ids,count,None)==0
  entries=(Entry*16384)();n=C.c_size_t();lib.mw_world_cache_instances.argtypes=[C.c_void_p,C.c_void_p,C.c_size_t,C.c_void_p];assert lib.mw_world_cache_instances(world,entries,len(entries),C.byref(n))==0
  raw=a.l2ra.read_bytes();carp=next(raw[(s+15)&~15:e]for k,s,e in chunks(raw)if k==0x3b800);data=C.create_string_buffer(carp);offsets=(C.c_uint32*65536)();grid=Grid();lib.mw_world_grid_open.argtypes=[C.c_void_p,C.c_size_t,C.c_void_p,C.c_size_t,C.c_void_p];assert lib.mw_world_grid_open(data,len(carp),offsets,len(offsets),C.byref(grid))==0
  lookup_slots=(LookupSlot*16384)();lookup=Lookup();lib.mw_world_cache_lookup_build.argtypes=[C.c_void_p,C.c_size_t,C.c_void_p,C.c_size_t,C.c_void_p];assert lib.mw_world_cache_lookup_build(entries,n.value,lookup_slots,len(lookup_slots),C.byref(lookup))==0
  scratch=(Entry*16384)();ctx=Global(C.pointer(grid),entries,n.value,scratch,len(scratch),0x5a0a54bd);ctx.lookup=C.pointer(lookup);lib.mw_world_position_global_find.argtypes=[C.POINTER(Global),C.POINTER(Position),C.c_void_p,C.c_bool];lib.mw_world_position_global_update.argtypes=[C.POINTER(Global),C.POINTER(Position),C.c_void_p,C.c_void_p,C.c_bool,C.c_bool];lib.mw_world_position_global_height.argtypes=[C.POINTER(Global),C.c_void_p,C.c_bool,C.c_void_p,C.c_void_p]
  ref=Ref(a.dol.read_bytes(),carp,entries[:n.value],estimate);rng=random.Random(0x308080);errors=[];hits=0;query_cases=0;height_cases=0;fallback_cases=0;fallback_hits=0;state=Position();plane=(C.c_float*4)(0,1,0,0);raw_state=bytes(60);raw_plane=struct.pack('>4f',*plane)
  for case in range(a.cases):
   e=entries[(case*137)%n.value];ci=C.string_at(e.instance,64);p=[-x for x in struct.unpack_from('>3f',ci,48)];p[0]+=rng.uniform(-20,20);p[2]+=rng.uniform(-20,20);p[1]+=rng.uniform(-200,300)
   if case%11==10:p[0]+=10000
   point=(C.c_float*3)(*p);p=list(point);state.offset=rng.choice([0,.025,.7,20]);raw_state=raw_state[:52]+struct.pack('>f',state.offset)+raw_state[56:];cache=bool(case%3);keep=bool(case%5)
   expected,ep,hit=ref.find(raw_state,p,cache,raw_plane,keep);actual=lib.mw_world_position_global_update(C.byref(ctx),C.byref(state),plane,point,cache,keep);bad=[]
   if actual!=hit:bad.append(['valid',actual,hit])
   if meaningful(pos_raw(state))!=meaningful(expected):bad.append('position state')
   if struct.pack('>4f',*plane)!=ep:bad.append('plane')
   if bad:errors.append(dict(case=case,bad=bad,point=p,state=pos_raw(state).hex(),expected=expected.hex(),plane=struct.pack('>4f',*plane).hex(),expected_plane=ep.hex()))
   raw_state,raw_plane=expected,ep;query_cases+=1;hits+=hit
   rigorous=case%2==1;eh,ey,en=ref.height(p,rigorous);height=C.c_float(123456);normal=(C.c_float*3)(123,456,789);got=lib.mw_world_position_global_height(C.byref(ctx),point,rigorous,C.byref(height),normal);height_cases+=1;fallback_cases+=ref.used_fallback;fallback_hits+=ref.used_fallback and eh==1
   if got!=eh or struct.pack('>f',height.value)!=ey or struct.pack('>3f',*normal)!=en:errors.append(dict(case=case,height=[got,eh],height_actual=height.value,height_expected=struct.unpack('>f',ey)[0],normals=[list(normal),struct.unpack('>3f',en)]))
  report=dict(cases=query_cases,height_cases=height_cases,rigorous_fallback_cases=fallback_cases,rigorous_fallback_hits=fallback_hits,hits=hits,mismatches=len(errors),first=errors[:2],scope='Original WGrid admission + unchanged globalFindClosestFaceInternal/listFindClosestFace/WWorldPos.Update GetWorldHeightAtPoint and full GetWorldHeightAtPointRigorous/CheckHitWorld vertical fallback. Source allocator/vector ownership boundaries preallocated; original global point and segment CI lists use unchanged respective FindNodes/GetInstanceListGuts. Unwritten triangle W/padding excluded; actual xyz/material/attributes/validity/counter/offset andplane/height compared. Static source identity CIs only; native rigorous path specializes the actual upward vertical segment; no generic ray/dynamic/rotated-CI claim.')
  a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report));lib.world_collision_runtime_close(world)
  if errors:raise SystemExit(1)
if __name__=='__main__':main()
