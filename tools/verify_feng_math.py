#!/usr/bin/env python3
"""Verify native original FEng scalar providers and converted lookup bounds.

Uses supplied SHA-pinned executable and external estimate oracle only offline.
No lookup or executable bytes are committed by this tool.
"""
import argparse
import ctypes as C
import hashlib
import json
import math
from pathlib import Path
import random
import struct
import subprocess
import tempfile
import zlib

from build_feng_math import build_feng_math,DOL_SHA256
from verify_feng_key import Reference,Math,word,f32
from vehicle_dolphin_frsqrte import DolphinFrsqrteReference
from unicorn import ppc_const as r


class Pack(C.Structure):
    _fields_=[('data',C.c_void_p),('bytes',C.c_size_t)]


def as_float(bits): return struct.unpack('=f',struct.pack('=I',bits))[0]


def verify(args):
    raw=args.dol.read_bytes();data=build_feng_math(raw)
    root=Path(__file__).resolve().parents[1]
    with tempfile.TemporaryDirectory(prefix='mw-feng-math-') as name, DolphinFrsqrteReference(args.dolphin_reference) as oracle:
        library=Path(name)/'math.so'
        subprocess.run(['cc','-shared','-fPIC','-O2','-fno-fast-math','-ffp-contract=off',
                        '-Wall','-Wextra','-Werror','-I'+str(root/'include'),
                        *[str(root/'source_bmw'/f) for f in ('mw_feng_math.c','mw_gekko_math.c','mw_original_camera_placement.c')],
                        '-lm','-o',str(library)],check=True)
        lib=C.CDLL(str(library))
        lib.mw_feng_math_open.argtypes=[C.POINTER(Pack),C.c_void_p,C.c_size_t]
        lib.mw_feng_math_open.restype=C.c_bool
        lib.mw_feng_math_bind.argtypes=[C.POINTER(Pack),C.POINTER(Math)]
        lib.mw_feng_math_bind.restype=C.c_bool
        lib.mw_feng_math_asin.argtypes=[C.POINTER(Pack),C.c_float,C.POINTER(C.c_uint16)]
        lib.mw_feng_math_asin.restype=C.c_bool
        for label in ('arc_cosine','sine','square_root'):
            fn=getattr(lib,'mw_feng_math_'+label)
            fn.argtypes=[C.c_float,C.POINTER(C.c_float),C.c_void_p];fn.restype=C.c_bool
        buffer=C.create_string_buffer(data);pack=Pack();assert lib.mw_feng_math_open(C.byref(pack),buffer,len(data))
        providers=Math();assert lib.mw_feng_math_bind(C.byref(pack),C.byref(providers))
        reference=Reference(raw,oracle)
        rng=random.Random(0x80188b24)
        counts={'asin_grid':0,'asin_edges_random':0,'arc_cosine':0,'sine':0,'square_root':0}

        def verify_asin(x,label):
            reference.putfloating(1,x);reference.call(0x8005d0a0)
            expected=reference.u.reg_read(r.UC_PPC_REG_3)&65535
            actual=C.c_uint16()
            if not lib.mw_feng_math_asin(C.byref(pack),x,C.byref(actual)) or actual.value!=expected:
                raise AssertionError(('asin',x,actual.value,expected))
            counts[label]+=1

        # Every original fixed-point input bucket, on both sides of zero.
        if not args.skip_grid:
            for fixed in range(65537):
                x=f32(fixed/65536)
                verify_asin(x,'asin_grid');verify_asin(-x,'asin_grid')
        edges={0.0,1.0,-1.0}
        # Every table cell boundary and neighboring binary32 values.
        for fixed in range(65537):
            if fixed<32768: boundary=fixed%2048==0
            else:
                step=32768;top=32768;segment=0
                while fixed>=top and segment<=10:step>>=1;segment+=1;top+=step
                boundary=(fixed-(top-step))%max(1,step>>4)==0
            if boundary and fixed:
                bits=word(f32(fixed/65536))
                for delta in (-1,0,1):
                    x=as_float(bits+delta)
                    if x<=1:edges.update((x,-x))
        for i in range(args.cases):edges.add(f32(rng.uniform(-1,1)))
        for x in sorted(edges):
            verify_asin(x,'asin_edges_random')
            expected=reference.scalar(0x80188b24,x);actual=C.c_float()
            if not providers.arc_cosine(x,C.byref(actual),providers.context) or word(actual.value)!=word(expected):
                raise AssertionError(('acos',x,actual.value,expected))
            counts['arc_cosine']+=1

        sine_values={0.0,-400.0,400.0}
        for encoded in range(0,65537,16):
            bits=word(f32(encoded/10430.3779296875))
            for delta in (-1,0,1):
                if bits+delta<0:continue
                x=as_float(bits+delta)
                sine_values.update((x,-x))
        for i in range(args.cases):sine_values.add(f32(rng.uniform(-400,400)))
        for x in sorted(sine_values):
            expected=reference.scalar(0x80188b04,x);actual=C.c_float()
            if not providers.sine(x,C.byref(actual),providers.context) or word(actual.value)!=word(expected):
                raise AssertionError(('sine',x,actual.value,expected))
            counts['sine']+=1

        sqrt_values={0.0,as_float(1),as_float(0x7f7fffff)}
        for exponent in range(1,255):
            for delta in (-1,0,1):sqrt_values.add(as_float((exponent<<23)+delta))
        cutoff=word(5.00000006675716e-11)
        for delta in range(-8,9):sqrt_values.add(as_float(cutoff+delta))
        for i in range(args.cases):sqrt_values.add(as_float(rng.randrange(0x7f800000)))
        for x in sorted(sqrt_values):
            expected=reference.scalar(0x80188aa4,x);actual=C.c_float()
            if not providers.square_root(x,C.byref(actual),providers.context) or word(actual.value)!=word(expected):
                raise AssertionError(('sqrt',x,actual.value,expected))
            counts['square_root']+=1

        rejected_packs=0
        def reject(packet,size=None):
            nonlocal rejected_packs
            buf=C.create_string_buffer(bytes(packet));out=Pack(0x1234,17)
            if lib.mw_feng_math_open(C.byref(out),buf,len(packet) if size is None else size) or out.data!=0x1234 or out.bytes!=17:
                raise AssertionError('Malformed pack accepted or changed output')
            rejected_packs+=1
        for size in (0,1,63,64,len(data)-1):reject(data,size)
        reject(data+b'\0')
        for i in range(len(data)):
            packet=bytearray(data);packet[i]^=1;reject(packet)
        for offset,replacement in [(16,208),(20,65),(24,4),(28,1),(32,0),
                                   (64,0x0001ffff),(64+4,0x7f800000),
                                   (64+16,0),(64+8+4,0xbf800000)]:
            packet=bytearray(data);struct.pack_into('<I',packet,offset,replacement)
            struct.pack_into('<I',packet,12,zlib.crc32(packet[16:]));reject(packet)
        # Valid unaligned source bytes must work, without casting raw floats.
        unaligned=C.create_string_buffer(b'\0'+data);opened=Pack()
        if not lib.mw_feng_math_open(C.byref(opened),C.byref(unaligned,1),len(data)):
            raise AssertionError('Valid unaligned pack rejected')
        rejected_scalar=0
        for fn,values in [(providers.arc_cosine,[math.nan,math.inf,-math.inf,-1.01,1.01]),
                          (providers.sine,[math.nan,math.inf,-math.inf,-401,401]),
                          (providers.square_root,[math.nan,math.inf,-math.inf,-1])]:
            for x in values:
                out=C.c_float(17.25)
                if fn(x,C.byref(out),providers.context) or out.value!=17.25:raise AssertionError('Scalar rejection changed output')
                rejected_scalar+=1
    return {'source_sha256':DOL_SHA256,'pack_bytes':len(data),
            'pack_sha256':hashlib.sha256(data).hexdigest(),'comparisons':counts,'bit_mismatches':0,
            'malformed_packs_rejected':rejected_packs,'scalar_rejections':rejected_scalar,
            'limits':['Offline PPC/Gekko numeric reference, not a console trace',
                      'Grid covers every bASin fixed bucket, not every binary32 input',
                      'Original lookup converted privately; no lookup or code bytes in source']}


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('dol',type=Path);p.add_argument('dolphin_reference',type=Path)
    p.add_argument('--cases',type=int,default=10000);p.add_argument('--skip-grid',action='store_true')
    p.add_argument('--output',type=Path);a=p.parse_args()
    if not 1<=a.cases<=100000:p.error('--cases must be1..100000')
    report=json.dumps(verify(a),indent=2)+'\n'
    if a.output:a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_text(report)
    print(report,end='')


if __name__=='__main__':main()
