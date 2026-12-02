#!/usr/bin/env python3
"""Offline unchanged CheckHitWorld comparison on actual static WGrid/NWC data."""
import argparse
import ctypes as C
import json
import random
import struct
import subprocess
import tempfile
from pathlib import Path
from vehicle_global_position_reference import Ref as GlobalReference
from vehicle_world_cache_reference import Entry, Grid, Lookup, LookupSlot, chunks
from vehicle_dolphin_frsqrte import DolphinFrsqrteReference
from verify_world_raycast_barriers import Hit

ROOT=Path(__file__).resolve().parents[1]
class Reference(GlobalReference):
    def __init__(self,*args):
        super().__init__(*args)
        self.extra_allowed+=((0x802f3e6c,0x802f423c),(0x803078e4,0x80307a00))
    def ray(self,start,end,mode,mask=0):
        self.segment_ids=self.segment(start,end,mask,mode)
        self.instructions=0;self.pair1={};u=self.u;r=self.reg
        u.mem_write(0x60000000,struct.pack('>II',mask,3))
        u.mem_write(0x63021000,struct.pack('>8f',*start,1,*end,1))
        u.mem_write(0x63022000,bytes(88))
        for n,v in [(1,0x7000ff00),(3,0x60000000),(4,0x63021000),(5,0x63022000),(6,mode)]:
            u.reg_write(r.UC_PPC_REG_0+n,v)
        u.reg_write(r.UC_PPC_REG_LR,0x6000fff0)
        u.emu_start(0x802f11bc,0x6000fff0,count=2000000,timeout=5000000)
        if u.reg_read(r.UC_PPC_REG_PC)!=0x6000fff0:raise ValueError('Original ray budget')
        return u.reg_read(r.UC_PPC_REG_3),bytes(u.mem_read(0x63022000,88))

def verify(a):
    with tempfile.TemporaryDirectory() as td,DolphinFrsqrteReference(a.dolphin) as estimate:
        so=Path(td)/'ray.so'
        sources=['mw_world_raycast','mw_world_raycast_grid','mw_world_segment_cache','mw_world_cache',
                 'world_collision_runtime','world_collision_query','mw_gekko_math']
        subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-ffp-contract=off',
                        '-shared','-fPIC','-Iinclude',*[f'source_bmw/{s}.c' for s in sources],'-lm','-o',str(so)],cwd=ROOT,check=True)
        lib=C.CDLL(str(so));world=C.create_string_buffer(128*1024);arena=C.create_string_buffer(8*1024*1024)
        lib.world_collision_runtime_open.argtypes=[C.c_void_p,C.c_char_p,C.c_void_p,C.c_size_t]
        assert lib.world_collision_runtime_open(world,bytes(a.world),arena,len(arena))==0
        nwc=a.world.read_bytes();at,count=struct.unpack_from('<I',nwc,20)[0],struct.unpack_from('<I',nwc,12)[0]
        ids=(C.c_uint16*count)(*[struct.unpack_from('<I',nwc,at+i*12)[0]for i in range(count)])
        lib.world_collision_runtime_activate.argtypes=[C.c_void_p,C.c_void_p,C.c_size_t,C.c_void_p]
        assert lib.world_collision_runtime_activate(world,ids,count,None)==0
        entries=(Entry*16384)();n=C.c_size_t()
        lib.mw_world_cache_instances.argtypes=[C.c_void_p,C.c_void_p,C.c_size_t,C.c_void_p]
        assert lib.mw_world_cache_instances(world,entries,len(entries),C.byref(n))==0
        raw=a.l2ra.read_bytes();carp=next(raw[(s+15)&~15:e]for k,s,e in chunks(raw)if k==0x3b800)
        data=C.create_string_buffer(carp);offsets=(C.c_uint32*65536)();grid=Grid()
        lib.mw_world_grid_open.argtypes=[C.c_void_p,C.c_size_t,C.c_void_p,C.c_size_t,C.c_void_p]
        assert lib.mw_world_grid_open(data,len(carp),offsets,len(offsets),C.byref(grid))==0
        slots=(LookupSlot*16384)();lookup=Lookup();scratch=(Entry*16384)()
        lib.mw_world_cache_lookup_build.argtypes=[C.c_void_p,C.c_size_t,C.c_void_p,C.c_size_t,C.c_void_p]
        assert lib.mw_world_cache_lookup_build(entries,n.value,slots,len(slots),C.byref(lookup))==0
        lib.mw_world_raycast_grid.argtypes=[C.c_void_p,C.c_void_p,C.c_void_p,C.c_void_p,C.c_uint32,C.c_uint,C.c_void_p,C.c_size_t,C.POINTER(Hit)]
        ref=Reference(a.dol.read_bytes(),carp,entries[:n.value],estimate)
        rng=random.Random(0x2f11bc);errors=[];hits=0
        for case in range(a.cases):
            ci=C.string_at(entries[case*137%n.value].instance,64)
            p=[-x for x in struct.unpack_from('>3f',ci,48)]
            start=(C.c_float*4)(p[0]+rng.uniform(-20,20),p[1]+rng.uniform(-30,30),p[2]+rng.uniform(-20,20),1)
            end=(C.c_float*4)(p[0]+rng.uniform(-20,20),p[1]+rng.uniform(-30,30),p[2]+rng.uniform(-20,20),1)
            mode=1+case%3;hit=Hit();mask=(0,0,0,1,4,0x40,0x80)[case%7] if a.mask_suite else 0
            got=lib.mw_world_raycast_grid(C.byref(grid),C.byref(lookup),start,end,mask,mode,scratch,len(scratch),C.byref(hit))
            expected,raw=ref.ray(list(start)[:3],list(end)[:3],mode,mask)
            bad=[]
            if got!=int(bool(expected)):bad.append('hit')
            if got==1 and expected:
                hits+=1
                if hit.kind!=raw[81]:bad.append('kind')
                if struct.pack('>3f',*hit.point[:3])!=raw[:12]:bad.append('point')
                if struct.pack('>3f',*hit.normal[:3])!=raw[16:28]:bad.append('normal')
                # The triangle caller leaves contact material unset; native
                # surface is separately resolved metadata from its real face.
                if hit.kind==2 and struct.pack('>I',hit.surface)!=raw[64:68]:bad.append('material')
            if bad:errors.append(dict(case=case,mode=mode,bad=bad,got=got,expected=expected,point=list(hit.point),normal=list(hit.normal),original=raw.hex()))
        lib.world_collision_runtime_close(world)
        return dict(cases=a.cases,mask_suite=a.mask_suite,hits=hits,mismatches=len(errors),first=errors[:4],
                    scope='Unchanged original CheckHitWorld and segment admission; allocator containers preallocated; actual static identity NWC instances')

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for name in ('dol','l2ra','world','dolphin','output'):p.add_argument('--'+name,type=Path,required=True)
    p.add_argument('--cases',type=int,default=128)
    p.add_argument('--mask-suite',action='store_true');a=p.parse_args()
    report=verify(a);a.output.write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
    if report['mismatches']:raise SystemExit(1)
