#!/usr/bin/env python3
"""Unchanged PVehicle cache producer and owner-before-behavior task oracle.

Private original executable inputs are never copied into the port. Numeric
calls use the real source interface vtables/getters. Task-order checks capture
external owner/behavior calls, without replacing dispatcher instructions.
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

from vehicle_chassis_tail_reference import OriginalTailReference
from vehicle_dolphin_frsqrte import DolphinFrsqrteReference
from vehicle_ppc_reference import DOL_SHA256

ROOT = Path(__file__).resolve().parents[1]


class Cache(C.Structure):
    _fields_ = [("local", C.c_float * 3), ("slip", C.c_float),
                ("signed_speed", C.c_float), ("absolute_speed", C.c_float),
                ("mode", C.c_uint32), ("ready", C.c_bool)]


class Inputs(C.Structure):
    _fields_ = [("matrix", C.c_float * 16), ("velocity", C.c_float * 3),
                ("body_present", C.c_bool), ("collision_present", C.c_bool)]


class Reference(OriginalTailReference):
    OWNER = 0x60001000
    BODY = 0x60004000

    def __init__(self, raw, sqrt):
        super().__init__(raw, sqrt)
        self.extra_allowed += (
            (0x80214358, 0x802144F0), (0x80214918, 0x80214938),
            (0x8022D8C0, 0x8022D8C8), (0x80266F3C, 0x80266F4C),
            (0x802670B8, 0x80267108), (0x80193BB4, 0x80193C74),
            (0x8005D1F0, 0x8005D338), (0x80193088, 0x801930A8),
            (0x80210428, 0x80210460), (0x802177D0, 0x802178A8),
            (0x80211E74, 0x80211F30),
        )
        self.cache_window = False
        self.order_window = False

    def _hook(self, u, pc, size, data):
        if self.cache_window and pc in (0x8021492C, 0x80214934):
            u.emu_stop()
            return
        if self.order_window and (pc == 0x80214778 or 0x6000F100 <= pc < 0x6000F140):
            self.events.append("owner" if pc == 0x80214778 else (pc - 0x6000F100) // 16)
            u.reg_write(self.reg.UC_PPC_REG_PC, u.reg_read(self.reg.UC_PPC_REG_LR))
            return
        super()._hook(u, pc, size, data)

    def _start(self, entry, extra=()):
        self.pair1 = {}
        self.instructions = 0
        u, r = self.u, self.reg
        u.mem_write(0x7000F000, bytes(4096))
        for register, value in ((r.UC_PPC_REG_1, 0x7000FF00),
                                (r.UC_PPC_REG_3, self.OWNER),
                                (r.UC_PPC_REG_LR, 0x6000FFF0), *extra):
            u.reg_write(register, value)
        u.emu_start(entry, 0x6000FFF0, count=60000, timeout=500000)

    def cache(self, previous, inputs):
        u, r = self.u, self.reg
        owner = bytearray(0x300)
        # Actual PVehicle ISimable vtable; its GetRigidBody this-adjustment and
        # leaf execute unchanged, rather than supplying a fake callback.
        struct.pack_into(">I", owner, 0x30, 0x803F8980)
        struct.pack_into(">I", owner, 0x78, self.BODY + 0x4C if inputs.body_present else 0)
        struct.pack_into(">I", owner, 0xF4, self.BODY + 0x58 if inputs.collision_present else 0)
        struct.pack_into(">2f", owner, 0x124, previous.signed_speed, previous.absolute_speed)
        struct.pack_into(">f", owner, 0x134, previous.slip)
        struct.pack_into(">3f", owner, 0x13C, *previous.local)
        struct.pack_into(">I", owner, 0x160, previous.mode)
        u.mem_write(self.OWNER, bytes(owner))
        body = bytearray(0x200)
        # Actual RBVehicle IRigidBody/ICollisionBody interfaces, with original
        # -4C/-58 this adjustments and original getters/transform/speed leaves.
        struct.pack_into(">I", body, 0x50, 0x80400D48)
        struct.pack_into(">I", body, 0x5C, 0x80400BE8)
        struct.pack_into(">I", body, 0x88, 0x60005000)
        u.mem_write(self.BODY, bytes(body))
        u.mem_write(0x60005000, struct.pack(">I", 0x60006000))
        u.mem_write(0x60006020, struct.pack(">3f", *inputs.velocity))
        u.mem_write(0x60006070, struct.pack(">16f", *inputs.matrix))
        self.cache_window = True
        self._start(0x80214918, ((r.UC_PPC_REG_31, self.OWNER),))
        self.cache_window = False
        if u.reg_read(r.UC_PPC_REG_PC) not in (0x8021492C, 0x80214934):
            raise ValueError("Original owner cache phase did not finish")
        return (bytes(u.mem_read(self.OWNER + 0x13C, 12)) +
                bytes(u.mem_read(self.OWNER + 0x134, 4)) +
                bytes(u.mem_read(self.OWNER + 0x124, 8)))

    def constructor(self):
        self.u.mem_write(self.OWNER, bytes([0x5A]) * 0x300)
        self.pair1 = {}
        self.instructions = 0
        r, u = self.reg, self.u
        u.reg_write(r.UC_PPC_REG_31, self.OWNER)
        u.reg_write(r.UC_PPC_REG_22, 0)  # actual normal DRIVER_HUMAN argument
        u.emu_start(0x80211E74, 0x80211F30, count=2000, timeout=500000)
        if u.reg_read(r.UC_PPC_REG_PC) != 0x80211F30:
            raise ValueError("Original constructor scalar window did not finish")
        return (bytes(u.mem_read(self.OWNER + 0x13C, 12)) +
                bytes(u.mem_read(self.OWNER + 0x134, 4)) +
                bytes(u.mem_read(self.OWNER + 0x124, 8)) +
                bytes(u.mem_read(self.OWNER + 0x160, 4)))

    def order(self, count, paused, behavior_paused_mask=0):
        u, r = self.u, self.reg
        owner = bytearray(0x300)
        struct.pack_into(">I", owner, 0x14, 0x803F8AD0)  # actual owner vtable
        struct.pack_into(">I", owner, 0x4C, int(paused))
        struct.pack_into(">I", owner, 0x7C, 0x6000E000)
        struct.pack_into(">I", owner, 0xA4, 0x60008000)
        u.mem_write(self.OWNER, bytes(owner))
        u.mem_write(0x60008000, struct.pack(">III", 0x60008100 if count else 0x60008000, 0, 0))
        for i in range(count):
            node, behavior, table = 0x60008100 + i * 16, 0x60009000 + i * 0x100, 0x6000B000 + i * 0x100
            u.mem_write(node, struct.pack(">III", node + 16 if i + 1 < count else 0x60008000, 0, behavior))
            b = bytearray(0x80)
            struct.pack_into(">I", b, 0x14, table)
            struct.pack_into(">I", b, 0x30, (behavior_paused_mask >> i) & 1)
            u.mem_write(behavior, bytes(b))
            u.mem_write(table + 0x38, struct.pack(">h2xI", 0, 0x6000F100 + i * 16))
        self.order_window = True
        self.events = []
        self._start(0x80210428, ((r.UC_PPC_REG_4, 0x6000E000),))
        self.order_window = False
        if u.reg_read(r.UC_PPC_REG_PC) != 0x6000FFF0:
            raise ValueError("Original task dispatcher did not finish")
        return self.events


def verify(dol, dolphin, output, cases):
    raw = dol.read_bytes()
    if hashlib.sha256(raw).hexdigest() != DOL_SHA256:
        raise ValueError("Unexpected source executable")
    shim = '''#include "mw_vehicle_source.h"
#include <string.h>
typedef struct {float local[3],slip,signed_speed,absolute_speed;unsigned mode;_Bool ready;} Cache;
typedef struct {float matrix[16],velocity[3];_Bool body_present,collision_present;} Inputs;
__attribute__((visibility("default"))) _Bool owner_cache(Cache *out,const Inputs *in){
 MwVehicleSourceContext c={0};c.physics_mode=out->mode;c.signed_speed_cache_present=out->ready;
 memcpy(c.owner_local_velocity,out->local,12);c.owner_slip_angle=out->slip;
 c.signed_speed_cache=out->signed_speed;c.absolute_speed_cache=out->absolute_speed;
 MwOriginalRigidBody b={0};memcpy(b.orientation,in->matrix,64);memcpy(b.velocity,in->velocity,12);
 if(!mw_vehicle_source_owner_tick(&c,in->body_present?&b:0,in->collision_present))return 0;
 memcpy(out->local,c.owner_local_velocity,12);out->slip=c.owner_slip_angle;
 out->signed_speed=c.signed_speed_cache;out->absolute_speed=c.absolute_speed_cache;
 out->ready=c.signed_speed_cache_present;return 1;
}
__attribute__((visibility("default"))) _Bool owner_construct(Cache *out){
 MwVehicleSourceParams p={1,2,50,0};MwVehicleSourceContext c;
 if(!mw_vehicle_source_context_init(&c,&p))return 0;
 memcpy(out->local,c.owner_local_velocity,12);out->slip=c.owner_slip_angle;
 out->signed_speed=c.signed_speed_cache;out->absolute_speed=c.absolute_speed_cache;
 out->mode=c.physics_mode;out->ready=c.signed_speed_cache_present;return 1;
}'''
    rng = random.Random(0x214358)
    counts = {"inactive": 0, "updated": 0, "missing_interface": 0}
    with tempfile.TemporaryDirectory(prefix="mw-owner-cache-") as directory, DolphinFrsqrteReference(dolphin) as sqrt:
        directory = Path(directory)
        (directory / "shim.c").write_text(shim)
        library = directory / "owner.so"
        subprocess.run([
            "cc", "-std=c11", "-O2", "-Wall", "-Wextra", "-Werror",
            "-fno-fast-math", "-ffp-contract=off", "-fvisibility=hidden",
            "-ffunction-sections", "-fdata-sections", "-shared", "-fPIC",
            "-I" + str(ROOT / "include"), str(directory / "shim.c"),
            *(str(ROOT / "source_bmw" / name) for name in (
                "mw_vehicle_source.c", "mw_physics_contact.c", "mw_gekko_math.c")),
            "-Wl,--gc-sections", "-lm", "-o", str(library),
        ], check=True)
        module = C.CDLL(str(library))
        native = module.owner_cache
        native.argtypes = [C.POINTER(Cache), C.POINTER(Inputs)]
        native.restype = C.c_bool
        reference = Reference(raw, sqrt)
        ctor = module.owner_construct
        ctor.argtypes = [C.POINTER(Cache)]
        ctor.restype = C.c_bool
        initial = Cache()
        assert ctor(C.byref(initial)) and initial.ready
        original_initial = reference.constructor()
        native_initial = struct.pack(">6fI", *initial.local, initial.slip,
                                     initial.signed_speed, initial.absolute_speed, initial.mode)
        if native_initial != original_initial:
            raise AssertionError(("constructor", original_initial.hex(), native_initial.hex()))
        for i in range(cases):
            angle = rng.uniform(-math.pi, math.pi)
            c, s = math.cos(angle), math.sin(angle)
            pitch = rng.uniform(-1.3, 1.3)
            cp, sp = math.cos(pitch), math.sin(pitch)
            inputs = Inputs()
            inputs.matrix[:] = (c, 0, -s, 0, s * sp, cp, c * sp, 0,
                                s * cp, -sp, c * cp, 0, 0, 0, 0, 1)
            inputs.velocity[:] = [rng.uniform(-200, 200) for _ in range(3)]
            if i % 11 == 0:
                inputs.velocity[:] = (0, rng.choice((-3, 0, 3)), 0)
            if i % 17 == 0:
                inputs.velocity[:] = (rng.choice((-1e-7, 1e-6)), 0, rng.choice((-1e-7, 1e-6)))
            inputs.body_present = i % 13 != 0
            inputs.collision_present = i % 19 != 0
            state = Cache()
            state.local[:] = [rng.uniform(-5, 5) for _ in range(3)]
            state.slip = rng.uniform(-.5, .5)
            state.signed_speed = rng.uniform(-100, 100)
            state.absolute_speed = abs(state.signed_speed)
            state.mode = 0 if i % 7 == 0 else 1
            state.ready = True
            expected = reference.cache(state, inputs)
            assert native(C.byref(state), C.byref(inputs))
            actual = struct.pack(">6f", *state.local, state.slip, state.signed_speed, state.absolute_speed)
            if actual != expected:
                raise AssertionError((i, expected.hex(), actual.hex(), list(inputs.velocity), list(inputs.matrix)))
            branch = "inactive" if not state.mode else ("updated" if inputs.body_present and inputs.collision_present else "missing_interface")
            counts[branch] += 1
        order_cases = 0
        for count in range(5):
            for paused in (False, True):
                for mask in range(1 << count):
                    expected = [] if paused else ["owner", *[i for i in range(count) if not (mask >> i) & 1]]
                    actual = reference.order(count, paused, mask)
                    if actual != expected:
                        raise AssertionError((count, paused, mask, expected, actual))
                    order_cases += 1
    report = {
        "source_dol_sha256": DOL_SHA256,
        "source_owner_cache_phase_cases": cases,
        "original_constructor_scalar_windows": 1,
        "source_cache_branches": counts,
        "original_owner_before_behaviors_dispatches": order_cases,
        "float_bit_mismatches": 0,
        "source_ranges": ["PVehicle cache conditional80214918..80214934", "complete UpdateLocalVelocities80214358..802144F0", "PVehicle/PhysicsObject OnTask80210428 and802177D0"],
        "interfaces": "Actual original ISimable, IRigidBody and ICollisionBody vtables/getters; dispatcher owner/behavior calls captured",
        "limits": ["Normal full-body cache stage, not complete owner gameplay or vehicle trajectories", "Emulated-body mode remains explicitly unsupported", "Dolphin/Gekko functional instruction model, not console hardware trace"],
    }
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_text(json.dumps(report, indent=2) + "\n")
    return report


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--dol", type=Path, required=True)
    parser.add_argument("--dolphin", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--cases", type=int, default=4096)
    args = parser.parse_args()
    print(json.dumps(verify(args.dol, args.dolphin, args.output, args.cases), indent=2))
