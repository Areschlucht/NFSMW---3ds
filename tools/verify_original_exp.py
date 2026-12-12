#!/usr/bin/env python3
"""Compare recovered camera-decay expf to bounded, unpatched USA GC code.

Private executable is caller supplied and SHA-pinned. Runs the exact numeric
function in the existing offline PPC harness; emits no original code/assets.
This verifies the exp helper, not the complete menu camera or hardware timing.
"""
import argparse
import ctypes
import hashlib
import json
import math
from pathlib import Path
import random
import struct
import subprocess
import tempfile

from map_recovery_contact_reference import OriginalContactReference
from unicorn import ppc_const as r

DOL_SHA256 = '33c5eae699f871beac059b6932475cad5e9f610bb2b2298e046d043757b94166'


def f32(value):
    return struct.unpack('>f', struct.pack('>f', value))[0]


def number(word):
    return struct.unpack('>f', struct.pack('>I', word))[0]


def words(value):
    return struct.unpack('>I', struct.pack('>f', value))[0]


def cases(count):
    values = {0.0, -0.0, -100.0}
    # Original reduction branches and scaling normal/subnormal boundary.
    boundaries = [0x317fffff, 0x31800000, 0x3eb17218, 0x3f851591,
                  words(f32(125*math.log(2))), words(f32(126*math.log(2))),
                  words(100.0)]
    for boundary in boundaries:
        for offset in range(-8, 9):
            value = -number(boundary+offset)
            if -100 <= value <= 0:
                values.add(value)
    # Every k-selection half step plus adjacent representable inputs.
    for k in range(145):
        boundary = words(f32((k+.5)*math.log(2)))
        for offset in (-2, -1, 0, 1, 2):
            value = -number(boundary+offset)
            if -100 <= value <= 0:
                values.add(value)
    # Actual authored frontend damping values at 60 Hz normalized time.
    for damping in (7.0, 8.0, 9.0, f32(12.3)):
        for tick in range(241):
            t = f32(tick/240)
            values.add(f32(f32(-damping)*f32(t*t)))
    rng = random.Random(0x8031c740)
    for i in range(count):
        if i%2:
            value = -number(rng.randrange(words(100.0)+1))
        else:
            value = f32(rng.uniform(-100, 0))
        values.add(value)
    return sorted(values)


def verify(dol, count):
    raw = dol.read_bytes()
    if hashlib.sha256(raw).hexdigest() != DOL_SHA256:
        raise ValueError('Wrong original USA GC executable')
    ref = OriginalContactReference(raw, None)
    ref.extra_allowed = ((0x8031c740, 0x8031c96c),)
    u = ref.u
    u.reg_write(r.UC_PPC_REG_13, 0x80506dc0)
    u.reg_write(r.UC_PPC_REG_2, 0x80516dc0)
    root = Path(__file__).resolve().parents[1]
    with tempfile.TemporaryDirectory(prefix='mw-exp-verify-') as name:
        library = Path(name)/'exp.so'
        subprocess.run(['cc', '-shared', '-fPIC', '-O2', '-fno-fast-math',
                        '-ffp-contract=off', '-Wall', '-Wextra', '-Werror',
                        '-I'+str(root/'include'),
                        str(root/'source_bmw/mw_original_exp.c'), '-lm',
                        '-o', str(library)], check=True)
        native = ctypes.CDLL(str(library)).mw_original_exp
        native.argtypes = [ctypes.c_float, ctypes.POINTER(ctypes.c_float)]
        native.restype = ctypes.c_bool
        values = cases(count)
        for x in values:
            u.reg_write(r.UC_PPC_REG_1, 0x7000ff00)
            u.reg_write(r.UC_PPC_REG_LR, 0x6000fff0)
            ref.putfloating(1, x)
            u.emu_start(0x8031c740, 0x6000fff0, count=1000)
            if u.reg_read(r.UC_PPC_REG_PC) != 0x6000fff0:
                raise ValueError('Original expf instruction budget exceeded')
            actual = ctypes.c_float()
            if not native(x, ctypes.byref(actual)):
                raise AssertionError(('native rejected', x))
            expected = f32(ref.floating(1))
            if words(actual.value) != words(expected):
                raise AssertionError((x, actual.value, expected,
                                      hex(words(actual.value)), hex(words(expected))))
        rejected = [math.nan, math.inf, -math.inf, 1.0, number(1),
                    -100.00000762939453, -101.0]
        for x in rejected:
            output = ctypes.c_float(17.25)
            if native(x, ctypes.byref(output)) or output.value != 17.25:
                raise AssertionError(('rejection changed output', x))
        if native(0, None):
            raise AssertionError('null output accepted')
    return {'source_sha256': DOL_SHA256, 'source_function': '8031c740..8031c96c',
            'domain': [-100, 0], 'random_candidates': count,
            'verified_inputs': len(values), 'bit_mismatches': 0,
            'rejected_inputs': len(rejected)+1,
            'limits': 'Finite binary32 exp helper only; offline PPC model, not complete camera or hardware validation'}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('dol', type=Path)
    parser.add_argument('--cases', type=int, default=20000)
    parser.add_argument('--output', type=Path)
    args = parser.parse_args()
    if not 1 <= args.cases <= 1000000:
        parser.error('--cases must be between 1 and 1000000')
    report = json.dumps(verify(args.dol, args.cases), indent=2)+'\n'
    if args.output:
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_text(report)
    print(report, end='')


if __name__ == '__main__':
    main()
