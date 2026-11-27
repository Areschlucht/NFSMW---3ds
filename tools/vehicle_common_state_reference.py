#!/usr/bin/env python3
"""Explicit private-input original ConvertWorldToLocal snapshot comparison.

Run directly with --dol and --output. No original executable bytes are copied
into the repository or result, and this is not full trajectory validation.
"""
import argparse
import ctypes as C
import hashlib
import json
import math
import random
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
def verify(dol, output, cases=4096):
    # Keep private-input/reference dependencies optional for normal discovery.
    sys.path.insert(0, str(ROOT / "tools"))
    from vehicle_chassis_tail_reference import OriginalTailReference
    from vehicle_ppc_reference import DOL_SHA256
    raw = dol.read_bytes()
    if hashlib.sha256(raw).hexdigest() != DOL_SHA256:
        raise ValueError("Unexpected source executable")
    reference = OriginalTailReference(raw, None)
    rng = random.Random(0x234F0C)
    with tempfile.TemporaryDirectory(prefix="mw-session-snapshot-") as directory:
        directory = Path(directory)
        shim = directory / "shim.c"
        shim.write_text(
            '#include "' + str(ROOT / "source_bmw/mw_driving_session.c") + '"\n'
            '__attribute__((visibility("default"))) void session_snapshot_local('
            'const float m[16],const float v[3],float out[3]){common_local(m,v,out);}\n'
        )
        library = directory / "snapshot.so"
        subprocess.run([
            "cc", "-std=c11", "-O2", "-Wall", "-Wextra", "-Werror",
            "-fno-fast-math", "-ffp-contract=off", "-fvisibility=hidden",
            "-ffunction-sections", "-fdata-sections", "-shared", "-fPIC",
            "-I" + str(ROOT / "include"), str(shim), "-Wl,--gc-sections",
            "-lm", "-o", str(library),
        ], check=True)
        native = C.CDLL(str(library)).session_snapshot_local
        native.argtypes = [C.POINTER(C.c_float)] * 3
        for case in range(cases):
            angle = rng.uniform(-math.pi, math.pi)
            c, s = math.cos(angle), math.sin(angle)
            matrix = (C.c_float * 16)(c, 0, -s, 0, 0, 1, 0, 0, s, 0, c, 0, 0, 0, 0, 1)
            # Nontrivial lanes expose incorrectly fused/nonfused dot products.
            if case % 3:
                for i in (1, 2, 4, 6, 8, 9):
                    matrix[i] = rng.uniform(-1, 1)
            vector = (C.c_float * 3)(*[rng.uniform(-300, 300) for _ in range(3)])
            u, r = reference.u, reference.reg
            reference.pair1 = {}
            reference.instructions = 0
            u.mem_write(0x60001088, struct.pack(">I", 0x60002000))
            u.mem_write(0x60002000, struct.pack(">I", 0x60004000))
            u.mem_write(0x60004070, struct.pack(">16f", *matrix))
            u.mem_write(0x60008000, struct.pack(">3f", *vector))
            u.mem_write(0x7000F000, bytes(4096))
            for register, value in (
                (r.UC_PPC_REG_1, 0x7000FF00), (r.UC_PPC_REG_3, 0x60001000),
                (r.UC_PPC_REG_4, 0x60008000), (r.UC_PPC_REG_5, 0),
                (r.UC_PPC_REG_LR, 0x6000FFF0),
            ):
                u.reg_write(register, value)
            u.emu_start(0x80234F0C, 0x6000FFF0, count=30000, timeout=500000)
            if u.reg_read(r.UC_PPC_REG_PC) != 0x6000FFF0:
                raise ValueError("Original ConvertWorldToLocal instruction budget exceeded")
            expected = bytes(u.mem_read(0x60008000, 12))
            result = (C.c_float * 3)()
            native(matrix, vector, result)
            actual = struct.pack(">3f", *result)
            if actual != expected:
                raise AssertionError((case, expected.hex(), actual.hex()))
    report = {
        "source_dol_sha256": DOL_SHA256,
        "complete_original_world_to_local_calls": cases,
        "float_bit_mismatches": 0,
        "source_range": "80234F0C..80235030 + unchanged VU0 helper801935A4",
        "limits": ["Bounded source snapshot transform; not complete vehicle trajectories"],
    }
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_text(json.dumps(report, indent=2) + "\n")
    return report


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--dol", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--cases", type=int, default=4096)
    args = parser.parse_args()
    print(json.dumps(verify(args.dol, args.output, args.cases), indent=2))
