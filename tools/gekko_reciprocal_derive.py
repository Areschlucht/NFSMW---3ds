#!/usr/bin/env python3
"""Identify and check float reciprocal estimate behavior by oracle queries.

The external implementation is compiled solely by the pinned host adapter.
No external lookup implementation is read, parsed or copied by this tool.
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
from vehicle_dolphin_reciprocal import DolphinReciprocalReference,COMMIT,SOURCES

ROOT=Path(__file__).resolve().parents[1]
def bits(v):return struct.unpack('>I',struct.pack('>f',v))[0]
def number(v):return struct.unpack('>f',struct.pack('>I',v))[0]


def verify(directory,output,exhaustive=False):
    errors=[];tables=[];cases=0;cells=0;rng=random.Random(0x801099a4)
    with DolphinReciprocalReference(directory) as oracle,tempfile.TemporaryDirectory(prefix='nfsmw-reciprocal-') as td:
        for segment in range(32):
            first=bits(oracle.estimate_float(1+segment/32))
            second=bits(oracle.estimate_float(1+segment/32+2/32768))
            tables.append([first&0x7fffff,first-second])
        library=Path(td)/'estimate.so'
        subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-pedantic','-shared','-fPIC','-I'+str(ROOT/'include'),str(ROOT/'source_bmw/mw_gekko_reciprocal.c'),'-o',str(library)],check=True)
        dll=C.CDLL(str(library));native=dll.mw_gekko_reciprocal_estimate;native.argtypes=[C.c_float];native.restype=C.c_float
        def compare(raw):
            nonlocal cases
            v=number(raw);actual=bits(native(v));expected=bits(oracle.estimate_float(v));cases+=1
            if actual!=expected:
                if len(errors)<20:errors.append([f'{raw:08x}',f'{actual:08x}',f'{expected:08x}'])
                else:raise ValueError('More than20 reciprocal mismatches')
        if exhaustive:
            for mantissa in range(1<<23):compare(0x3f800000|mantissa);cells+=1
        else:
            for tick in range(32768):
                for low in (0,1,127,255):compare(0x3f800000|(tick<<8)|low);cells+=1
        for exponent in range(255):
            for mantissa in (0,1,0x3fffff,0x7fffff,rng.getrandbits(23)):
                for sign in (0,1<<31):compare(sign|(exponent<<23)|mantissa)
        for bit in range(23):
            for sign in (0,1<<31):compare(sign|1<<bit)
        for raw in (0x7f800000,0xff800000,0x7fc00000,0x7fffffff,0xffc12345,0x7f800001):compare(raw)
        for unused in range(100000):compare(rng.getrandbits(32))
    report=dict(method='64 functional endpoint queries; independent 32segment half-step interpolation and IEEE float exponent reconstruction',
        reference_commit=COMMIT,reference_source_sha256=SOURCES,segments=tables,normalized_mantissas=cells,
        total_bit_comparisons=cases,mismatches=len(errors),examples=errors,
        native_source_sha256=hashlib.sha256((ROOT/'source_bmw/mw_gekko_reciprocal.c').read_bytes()).hexdigest(),
        scope='Float input/output functional reciprocal estimate only; not exception/FPSCR or hardware frame validation')
    output.parent.mkdir(parents=True,exist_ok=True);output.write_text(json.dumps(report,indent=2)+'\n')
    if errors:raise ValueError(errors)
    return report


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--dolphin',type=Path,required=True);p.add_argument('--output',type=Path,required=True);p.add_argument('--exhaustive',action='store_true')
    a=p.parse_args();r=verify(a.dolphin,a.output,a.exhaustive);print(json.dumps({k:v for k,v in r.items()if k not in ('segments','reference_source_sha256')},indent=2))
