#!/usr/bin/env python3
"""Compare native ordered wall-list query with unchanged original wall contact.

Private DOL and checksum-pinned Dolphin estimate sources are explicit inputs.
Only static identity instances are covered; mixed triangle/wall caller parity
and police integration are separate work.
"""
import argparse
import ctypes as C
import json
import random
import struct
import subprocess
import tempfile
from pathlib import Path
from map_recovery_contact_reference import OriginalContactReference
from vehicle_dolphin_frsqrte import DolphinFrsqrteReference
from verify_source_wheel_world import Entry

ROOT = Path(__file__).resolve().parents[1]
class Query(C.Structure):
    _fields_ = [('start', C.c_float*4), ('end', C.c_float*4), ('length', C.c_float)]
class Hit(C.Structure):
    _fields_ = [('point', C.c_float*4), ('normal', C.c_float*4),
                ('surface', C.c_uint32), ('ci', C.c_uint32), ('asset', C.c_uint32),
                ('kind', C.c_uint16), ('section', C.c_uint16), ('wall', C.c_uint16)]
class List(C.Structure):
    _fields_ = [('entries', C.POINTER(Entry)), ('count', C.c_size_t), ('ordered', C.c_bool)]

def verify(a):
    errors=[];hits=0;rng=random.Random(0x802f3e6c)
    with tempfile.TemporaryDirectory() as td, DolphinFrsqrteReference(a.dolphin) as estimate:
        so=Path(td)/'ray.so'
        subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-ffp-contract=off',
                        '-shared','-fPIC','-I'+str(ROOT/'include'),
                        *[str(ROOT/'source_bmw'/n) for n in ('mw_world_raycast.c','mw_world_segment_cache.c','mw_world_cache.c','world_collision_query.c','mw_gekko_math.c')],
                        '-ffunction-sections','-fdata-sections','-Wl,--gc-sections',
                        '-lm','-o',str(so)],check=True)
        lib=C.CDLL(str(so));lib.mw_world_raycast_prepare.argtypes=[C.POINTER(C.c_float),C.POINTER(C.c_float),C.POINTER(Query)]
        lib.mw_world_raycast_list.argtypes=[C.POINTER(List),C.POINTER(Query),C.c_uint32,C.c_uint,C.POINTER(Hit)]
        ref=OriginalContactReference(a.dol.read_bytes(),estimate)
        for case in range(a.cases):
            ci=bytearray(64);struct.pack_into('>f',ci,0,1);struct.pack_into('>f',ci,40,1)
            asset=bytearray(52);struct.pack_into('>4H',asset,0,0,0,1,32);asset[9]=1;struct.pack_into('>H',asset,10,4)
            x,z=rng.uniform(-50,50),rng.uniform(-50,50)
            struct.pack_into('>3f',asset,16,x,-3,z-5);struct.pack_into('>3f',asset,32,x,3,z+5);struct.pack_into('>f',asset,44,.1)
            struct.pack_into('>I',asset,48,0x12345678)
            height=rng.choice([0,1,-1,3,-3,4]);direction=-1 if case%2 else 1
            start=(C.c_float*4)(x-direction*10,height,z,1);end=(C.c_float*4)(x+direction*10,height,z,1)
            cb=C.create_string_buffer(bytes(ci));ab=C.create_string_buffer(bytes(asset))
            entry=Entry(C.addressof(cb),C.addressof(ab),len(asset),0,0,0,0,0,0,0,0,0)
            q=Query();assert lib.mw_world_raycast_prepare(start,end,C.byref(q))==1
            hit=Hit();lst=List(C.pointer(entry),1,True)
            got=lib.mw_world_raycast_list(C.byref(lst),C.byref(q),0,2,C.byref(hit))
            expected=ref.query_wall_contact(list(start)[:3],list(end)[:3],bytes(ci),bytes(asset))
            hits+=got==1
            bad=got!=int(expected['hit'])
            if got==1 and expected['hit']:
                bad |= struct.pack('>3f',*hit.point[:3])!=struct.pack('>3f',*expected['point'])
                bad |= struct.pack('>3f',*hit.normal[:3])!=struct.pack('>3f',*expected['normal'])
            if bad:errors.append(dict(case=case,got=got,expected=expected,point=list(hit.point),normal=list(hit.normal)))
    return dict(cases=a.cases,hits=hits,mismatches=len(errors),first=errors[:3],
                scope='Unchanged original wall contact vs static identity native barrier query; synthetic source-format banks, both ray directions and strict height edges')

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for name in ('dol','dolphin','output'):p.add_argument('--'+name,type=Path,required=True)
    p.add_argument('--cases',type=int,default=256);args=p.parse_args()
    report=verify(args);args.output.write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
    if report['mismatches']:raise SystemExit(1)
