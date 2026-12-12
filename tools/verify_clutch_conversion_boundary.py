#!/usr/bin/env python3
"""Check clutch boundary decisions against the original USA GameCube code.

Reuses the existing bounded original-instruction runner. Synthetic state is
supplied at its documented task boundaries; no complete engine is inferred.
"""
import argparse
import ctypes as C
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import tempfile
from vehicle_transmission_verify import TransmissionReference
from vehicle_ppc_reference import DOL_SHA256

ROOT=Path(__file__).resolve().parents[1]
def f32(value):return struct.unpack('<f',struct.pack('<f',value))[0]
def bits(value):return struct.pack('<f',value)
def adjacent(value,offset):
    raw=struct.unpack('<I',bits(value))[0]
    return struct.unpack('<f',struct.pack('<I',raw+offset))[0]
class State(C.Structure):
    _fields_=[('mode',C.c_uint),('remaining',C.c_float),('duration',C.c_float)]

def verify(dol):
    reference=TransmissionReference(dol.read_bytes());cases=0;differences=[];first=None
    with tempfile.TemporaryDirectory(prefix='nfsmw-clutch-boundary-') as tmp:
        so=Path(tmp)/'native.so'
        subprocess.run(['cc','-std=c11','-O2','-ffp-contract=off','-shared','-fPIC','-I'+str(ROOT/'include'),
            str(ROOT/'source_bmw/mw_physics_transmission.c'),str(ROOT/'source_bmw/mw_physics_engine.c'),'-lm','-o',str(so)],check=True)
        lib=C.CDLL(str(so));step=lib.mw_physics_transmission_clutch_update
        step.argtypes=[C.POINTER(State),C.c_uint,*([C.c_float]*5),C.POINTER(C.c_float)];step.restype=C.c_bool
        def case(mode,remaining,duration,gear,seconds,engine,shaft,throttle,idle):
            nonlocal cases,first
            args=[mode,f32(remaining),f32(duration),gear,*map(f32,(seconds,engine,shaft,throttle,idle))]
            expected=reference.clutch_update(*args)
            state=State(*args[:3]);blend=C.c_float()
            assert step(C.byref(state),args[3],*args[4:],C.byref(blend))
            actual=(state.mode,state.remaining,state.duration,blend.value);cases+=1
            if first is None:first={'input':args,'original':expected,'native':actual}
            if expected[0]!=actual[0] or list(map(bits,expected[1:]))!=list(map(bits,actual[1:])):
                differences.append({'input':args,'original':expected,'native':actual})
        # Exact first divergent case from the unadapted upstream C++ run.
        case(2,-.100000009,.25,0,.5,335.103271,0,.099999994,800)
        case(2,-.100000009,.25,0,.5,335.103271,335.103271,.099999994,800)
        for idle in (800,1000,1234.5):
            for gear in (0,1,2,3):
                upstream_limit=f32(f32((2400 if gear==0 else 800)/f32(9.5492958))+f32(idle/f32(9.5492958)))
                for mode in (0,1,2):
                    for remaining,duration in ((0,0),(.05,.05),(.25,.25),(-.1,.25)):
                        for seconds in (0,1/60,.5):
                            for throttle in (adjacent(.1,-1),f32(.1)):
                                for speed in (adjacent(upstream_limit,-1),upstream_limit,adjacent(upstream_limit,1)):
                                    case(mode,remaining,duration,gear,seconds,speed,speed,throttle,idle)
    return dict(native_files={str(p.relative_to(ROOT)):hashlib.sha256(p.read_bytes()).hexdigest() for p in (ROOT/'source_bmw/mw_physics_transmission.c',ROOT/'source_bmw/mw_physics_engine.c')},dol_sha256=DOL_SHA256,cases=cases,differences=len(differences),first_differences=differences[:3],
        upstream_first_disagreement_replayed=first,original_windows=['802578A8..80257988','80257AF0..80257BA8'],
        original_reciprocal_literal=reference.dol.f32(0x803fbb0c),
        scope='Isolated countdown/coupling and engagement policy with supplied input and idle state; not full engine/vehicle trajectories')

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--dol',type=Path,required=True);parser.add_argument('--report',type=Path,required=True)
    args=parser.parse_args();report=verify(args.dol);output=json.dumps(report,indent=2)+'\n'
    args.report.write_text(output);print(output,end='');raise SystemExit(bool(report['differences']))
