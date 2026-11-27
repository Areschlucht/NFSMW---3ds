#!/usr/bin/env python3
"""Compare original full steering through zero-clock average sentinel wraps."""
import argparse
import ctypes as C
import json
from pathlib import Path
import struct
import subprocess
import tempfile

from vehicle_player_input_reference import PlayerReference, SteeringState, SteeringInput, f32

ROOT = Path(__file__).resolve().parents[1]


def verify(dol, output):
    reference = PlayerReference(dol.read_bytes())
    with tempfile.TemporaryDirectory(prefix="mw-source-average-wrap-") as directory:
        directory = Path(directory)
        shim = directory / "shim.c"
        shim.write_text('''#include "mw_original_player_input.h"
__attribute__((visibility("default"))) _Bool wrap_init(MwPlayerSteeringState *s){return mw_player_steering_init(s);}
__attribute__((visibility("default"))) _Bool wrap_step(MwPlayerSteeringState *s,const MwPlayerSteeringInput *i,float *v){return mw_player_steering_step(s,i,v);}
''')
        library = directory / "wrap.so"
        subprocess.run([
            "cc", "-std=c11", "-O2", "-Wall", "-Wextra", "-Werror",
            "-fno-fast-math", "-ffp-contract=off", "-shared", "-fPIC",
            "-fvisibility=hidden", "-ffunction-sections", "-fdata-sections",
            "-I" + str(ROOT / "include"), str(shim),
            str(ROOT / "source_bmw/mw_original_player_input.c"),
            "-Wl,--gc-sections", "-lm", "-o", str(library),
        ], check=True)
        native = C.CDLL(str(library))
        native.wrap_init.argtypes = [C.POINTER(SteeringState)]
        native.wrap_init.restype = C.c_bool
        native.wrap_step.argtypes = [C.POINTER(SteeringState), C.POINTER(SteeringInput), C.POINTER(C.c_float)]
        native.wrap_step.restype = C.c_bool
        total, count34 = 0, 0
        for origin in (0, 1, 100):
            state = SteeringState()
            assert native.wrap_init(C.byref(state))
            original = SteeringState.from_buffer_copy(bytes(state))
            time, dt = f32(origin), f32(1 / 60)
            for tick in range(512):
                steering = 0 if tick < 120 else (.4 if tick < 240 else (-.4 if tick < 360 else 0))
                inputs = SteeringInput(raw_steering=steering, forward_speed=0, brake=1,
                                       seconds=dt, time=time, tire_steering=1)
                original, expected_turns = reference.steering(original, inputs)
                turns = C.c_float()
                assert native.wrap_step(C.byref(state), C.byref(inputs), C.byref(turns))
                if bytes(state) != bytes(original) or struct.pack(">f", turns.value) != struct.pack(">f", expected_turns):
                    raise AssertionError((origin, tick, state.input_average.count, original.input_average.count))
                total += 1
                count34 += original.input_average.count == 34
                time = f32(time + dt)
    report = dict(complete_original_steering_calls=total, source_input_count34_cases=count34,
                  float_bit_mismatches=0, start_clocks=[0, 1, 100],
                  limits=["Complete steering/input-average component; not full vehicle trajectories"])
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_text(json.dumps(report, indent=2) + "\n")
    return report


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--dol", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    print(json.dumps(verify(args.dol, args.output), indent=2))
