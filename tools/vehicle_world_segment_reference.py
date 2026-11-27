#!/usr/bin/env python3
"""Whole unchanged original segment FindNodes/admission comparison, private assets."""
import argparse,ctypes as C,json,random,struct,subprocess,tempfile
from pathlib import Path
from vehicle_world_cache_reference import Entry,Grid,List,Lookup,LookupSlot,chunks
from vehicle_global_position_reference import Ref
from vehicle_dolphin_frsqrte import DolphinFrsqrteReference
ROOT=Path(__file__).resolve().parents[1]
def main():
 ap=argparse.ArgumentParser();ap.add_argument('--dol',type=Path,required=True);ap.add_argument('--l2ra',type=Path,required=True);ap.add_argument('--world',type=Path,required=True);ap.add_argument('--dolphin-reference',type=Path,required=True);ap.add_argument('--cases',type=int,default=256);ap.add_argument('--output',type=Path,required=True);a=ap.parse_args()
 raw=a.l2ra.read_bytes();carp=next(raw[(s+15)&~15:e] for k,s,e in chunks(raw) if k==0x3b800)
 with tempfile.TemporaryDirectory() as t:
  so=Path(t)/'cache.so';subprocess.run(['cc','-std=c11','-Wall','-Wextra','-Werror','-ffp-contract=off','-shared','-fPIC','-Iinclude','source_bmw/mw_world_cache.c','source_bmw/mw_world_segment_cache.c','source_bmw/world_collision_runtime.c','source_bmw/world_collision_query.c','source_bmw/mw_gekko_math.c','-lm','-o',str(so)],cwd=ROOT,check=True);lib=C.CDLL(str(so))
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

  lib.mw_world_grid_segment_instances_indexed.argtypes=[C.c_void_p,C.c_void_p,C.c_void_p,C.c_void_p,C.c_uint32,C.c_uint32,C.c_void_p,C.c_size_t,C.c_void_p]
  out=(Entry*16384)();errors=[];admissions=0;rng=random.Random(0x2f5ff8)
  with DolphinFrsqrteReference(a.dolphin_reference) as estimate:
   ref=Ref(a.dol.read_bytes(),carp,entries[:n.value],estimate)
   for case in range(a.cases):
    e=entries[(case*137)%n.value];ci=C.string_at(e.instance,64);p=[-x for x in struct.unpack_from('>3f',ci,48)]
    p=[p[0]+rng.uniform(-40,40),p[1]+rng.uniform(-40,40),p[2]+rng.uniform(-40,40)]
    scale=[0,.001,1,30,100,2000,20000][case%7];q=[p[i]+rng.uniform(-scale,scale) for i in range(3)]
    if case%11==0:q=[p[0],p[1]+1000,p[2]]
    if case%13==0:p[0]+=20000
    start=(C.c_float*4)(*p,1);end=(C.c_float*4)(*q,1);mask=[0,0,2,0x40,0x80][case%5];mode=case%4
    
    try:expected=ref.segment(list(start),list(end),mask,mode)
    except Exception:
     print('case',case,'pc',hex(ref.u.reg_read(ref.reg.UC_PPC_REG_PC)),'r13',hex(ref.u.reg_read(ref.reg.UC_PPC_REG_13)));raise
    lst=List();rc=lib.mw_world_grid_segment_instances_indexed(C.byref(g),C.byref(lookup),start,end,mask,mode,out,len(out),C.byref(lst));assert rc==0 and lst.original_order
    got=[out[j].collision<<16|out[j].index for j in range(lst.count)];admissions+=len(got)
    if got!=expected:errors.append(dict(case=case,start=list(start),end=list(end),mask=mask,mode=mode,got=got,expected=expected))
    if got:
     before=bytes(out);small=List();rc=lib.mw_world_grid_segment_instances_indexed(C.byref(g),C.byref(lookup),start,end,mask,mode,out,len(got)-1,C.byref(small));assert rc<0 and small.count==len(got) and not small.original_order and bytes(out)==before
  report=dict(cases=a.cases,admissions=admissions,mismatches=len(errors),first=errors[:4],scope='Whole unchanged original802F5FF8 +802F241C; real immutable L2RA grid and real NWC live candidate identities. Static lists, modes0..3, exclusion masks, reversed/octant/vertical/degenerate/clipped/outside/100-node fallback paths; capacity transactional. Fixture activates all groups; no dynamic registry claim.')
  a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report));lib.world_collision_runtime_close(world)
  if errors:raise SystemExit(1)
if __name__=='__main__':main()
