#!/usr/bin/env python3
"""Compare native authored UI transforms with original MakeRenderMatrix.

Original FNGs and executable remain private. This checks local/parent matrix
composition and BGRA modulation, not sorting, clipping, drawing or visibility.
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
from build_frontend_scene import HASHES
from frontend_fng_layout import parse_package
from map_recovery_contact_reference import OriginalContactReference
from unicorn import ppc_const as R


class Data(C.Structure):
    _fields_ = [('color', C.c_int32*4), ('pivot', C.c_float*3),
                ('position', C.c_float*3), ('rotation', C.c_float*4), ('size', C.c_float*3)]


def be(data):
    return struct.pack('>4i13f', *struct.unpack('=4i13f', bytes(data)))


def verify(dol, directory):
    raw = dol.read_bytes()
    if hashlib.sha256(raw).hexdigest() != HASHES['dol']:
        raise ValueError('Wrong original executable')
    ref = OriginalContactReference(raw, None)
    ref.extra_allowed = ((0x8016a8ac, 0x8016aba8), (0x80329e28, 0x80329fa4),
                        (0x80081770, 0x80081830), (0x8005e024, 0x8005e050),
                        (0x8010ab28, 0x8010ab58), (0x8018fec8, 0x8018fef0))
    u = ref.u
    u.reg_write(R.UC_PPC_REG_2, 0x80516dc0)
    u.reg_write(R.UC_PPC_REG_13, 0x80506dc0)
    rows = []
    seen = set()
    for path in sorted(directory.glob('*.fng')):
        data = path.read_bytes(); key = hashlib.sha256(data).hexdigest()
        if key in seen:
            continue
        seen.add(key)
        for obj in parse_package(data)['objects']:
            rows.append((path.name+':'+hex(obj['guid']), Data.from_buffer_copy(bytes.fromhex(obj['static']['raw_hex'])[:68])))
    rng = random.Random(0x8016a8ac)
    authored = len(rows)
    for n in range(512):
        d = Data()
        d.color[:] = [rng.randrange(-255, 511) for _ in range(4)]
        d.pivot[:] = [rng.uniform(-200, 200) for _ in range(3)] if n%2 else [0]*3
        d.position[:] = [rng.uniform(-500, 500) for _ in range(3)]
        d.rotation[:] = [rng.uniform(-1, 1) for _ in range(4)] if n%3 else [0, 0, 0, 1]
        d.size[:] = [rng.uniform(-2, 2) for _ in range(3)] if n%5 else [1]*3
        rows.append(('synthetic-'+str(n), d))
    root = Path(__file__).resolve().parents[1]
    with tempfile.TemporaryDirectory(prefix='mw-fe-transform-') as tmp:
        so = Path(tmp)/'native.so'
        subprocess.run(['cc', '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror',
                        '-ffp-contract=off', '-fPIC', '-shared', '-I'+str(root/'include'),
                        str(root/'source_bmw/mw_feng_transform.c'), '-lm', '-o', str(so)], check=True)
        lib = C.CDLL(str(so)); matrix = C.c_float*16; color = C.c_int32*4; bytecolor = C.c_uint8*4
        func = lib.mw_feng_transform
        func.argtypes = [C.POINTER(Data), C.c_float, C.POINTER(C.c_float),
                         C.POINTER(C.c_uint8), C.POINTER(C.c_float), C.POINTER(C.c_int32)]
        func.restype = C.c_bool
        count = 0
        for name, d in rows:
            for parent in (False, True):
                extra = C.c_float(rng.choice((1, 1, .5, .8, 1.25))).value
                p = matrix(*[rng.uniform(-2, 2) for _ in range(16)])
                pc = bytecolor(*[rng.randrange(256) for _ in range(4)])
                u.mem_write(0x60000000, be(d))
                context = bytearray(160)
                context[:64] = struct.pack('>16f', *p)
                context[156:160] = bytes([pc[3], pc[2], pc[1], pc[0]])
                u.mem_write(0x600040a4, bytes(context))
                for reg, value in ((3, 0x60004000), (4, 0x60000000), (5, 0x60001000),
                                   (6, 0x60001100), (7, int(parent))):
                    u.reg_write(R.UC_PPC_REG_0+reg, value)
                ref.putfloating(1, extra)
                u.reg_write(R.UC_PPC_REG_1, 0x7000f000)
                u.reg_write(R.UC_PPC_REG_LR, 0x6000fff0)
                u.emu_start(0x8016a8ac, 0x6000fff0, count=10000)
                assert u.reg_read(R.UC_PPC_REG_PC) == 0x6000fff0
                out, oc = matrix(), color()
                assert func(C.byref(d), extra, p if parent else None, pc if parent else None, out, oc), name
                expected = bytes(u.mem_read(0x60001000, 64))+bytes(u.mem_read(0x60001100, 16))
                actual = struct.pack('>16f4i', *out, *oc)
                if actual != expected:
                    raise AssertionError((name, parent, extra,
                        [(i, actual[i:i+4].hex(), expected[i:i+4].hex()) for i in range(0, 80, 4) if actual[i:i+4] != expected[i:i+4]][:10]))
                count += 1
        reject = 0
        good = Data(); good.color[:] = [255]*4; good.rotation[3] = 1; good.size[:] = [1]*3
        for at in range(13):
            for bad in (float('nan'), float('inf'), -float('inf')):
                d = Data.from_buffer_copy(bytes(good))
                C.cast(C.byref(d, 16), C.POINTER(C.c_float))[at] = bad
                out = matrix(*range(16)); oc = color(1, 2, 3, 4); before = bytes(out)+bytes(oc)
                assert not func(C.byref(d), 1, None, None, out, oc)
                assert bytes(out)+bytes(oc) == before
                reject += 1
        return {'schema': 1, 'source_dol_sha256': HASHES['dol'], 'unique_packages': len(seen),
                'authored_objects': authored, 'synthetic_objects': 512, 'matrix_color_cases': count,
                'bit_mismatches': 0, 'nonfinite_rejections': reject,
                'scope': 'Original MakeRenderMatrix local transform, parent matrix and BGRA modulation; clipping, sorting, screen offset, drawing and visibility excluded'}


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--dol', type=Path, required=True)
    p.add_argument('--fng-directory', type=Path, required=True)
    p.add_argument('--output', type=Path, required=True)
    a = p.parse_args(); result = verify(a.dol, a.fng_directory)
    a.output.parent.mkdir(parents=True, exist_ok=True)
    a.output.write_text(json.dumps(result, indent=2)+'\n'); print(json.dumps(result))


if __name__ == '__main__':
    main()
