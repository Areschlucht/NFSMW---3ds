#!/usr/bin/env python3
"""Compare native menu animation against unpatched original automatic update.

Runs SetDesiredOrientation and Update through the original numeric state update,
stopping before camera-matrix/render consumers. Input bytes remain private.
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
import zlib
from build_frontend_camera import build_frontend_camera
from build_frontend_scene import HASHES
from map_recovery_contact_reference import OriginalContactReference
from unicorn import ppc_const as R


class Record(C.Structure):
    _fields_ = [('data', C.c_float*8), ('seconds', C.c_float),
                ('damping', C.c_float), ('periods', C.c_int32), ('key', C.c_uint32)]


class State(C.Structure):
    _fields_ = [('current', C.c_float*8), ('start', C.c_float*8), ('goal', C.c_float*8),
                ('elapsed', C.c_float), ('duration', C.c_float), ('damping', C.c_float),
                ('periods', C.c_int32), ('mode', C.c_uint32), ('initialized', C.c_bool)]


class Pack(C.Structure):
    _fields_ = [('data', C.c_void_p), ('bytes', C.c_size_t)]


def be(values):
    return struct.pack('>'+str(len(values))+'f', *values)


def verify(dol, report):
    raw = dol.read_bytes()
    if hashlib.sha256(raw).hexdigest() != HASHES['dol']:
        raise ValueError('Wrong original executable')
    blob = build_frontend_camera(report)
    ref = OriginalContactReference(raw, None)
    ref.extra_allowed = ((0x80078288, 0x800786fc), (0x80078bc8, 0x80078d64),
        (0x8031c740, 0x8031c96c), (0x8031dad0, 0x8031dbd0),
        (0x8031dcbc, 0x8031dd98), (0x8031e4bc, 0x8031e654),
        (0x8031e868, 0x8031f4c0), (0x8031dbd0, 0x8031dc98),
        (0x8031e07c, 0x8031e1cc), (0x80041b14, 0x80041b34))
    u = ref.u
    u.reg_write(R.UC_PPC_REG_2, 0x80516dc0)
    u.reg_write(R.UC_PPC_REG_13, 0x80506dc0)
    root = Path(__file__).resolve().parents[1]
    with tempfile.TemporaryDirectory(prefix='mw-fe-camera-') as tmp:
        library = Path(tmp)/'camera.so'
        subprocess.run(['cc', '-std=c11', '-O2', '-fPIC', '-shared', '-ffp-contract=off',
            '-Wall', '-Wextra', '-Werror', '-I'+str(root/'include'),
            *[str(root/'source_bmw'/name) for name in ('mw_frontend_camera.c',
              'mw_original_exp.c', 'mw_original_player_input.c', 'mw_physics_grip.c')],
            '-lm', '-o', str(library)], check=True)
        lib = C.CDLL(str(library))
        lib.mw_frontend_camera_open.argtypes = [C.POINTER(Pack), C.c_void_p, C.c_size_t]
        lib.mw_frontend_camera_open.restype = C.c_bool
        lib.mw_frontend_camera_record.argtypes = [C.POINTER(Pack), C.c_char_p, C.POINTER(Record)]
        lib.mw_frontend_camera_record.restype = C.c_bool
        for name in ('start', 'desire'):
            func = getattr(lib, 'mw_frontend_camera_'+name)
            func.argtypes = [C.POINTER(State), C.POINTER(Record)]
            func.restype = C.c_bool
        lib.mw_frontend_camera_step.argtypes = [C.POINTER(State), C.c_float]
        lib.mw_frontend_camera_step.restype = C.c_bool
        buf = C.create_string_buffer(blob)
        pack = Pack()
        assert lib.mw_frontend_camera_open(C.byref(pack), buf, len(blob))
        records = []
        for name in sorted(report['cameras']):
            row = Record()
            assert lib.mw_frontend_camera_record(C.byref(pack), name.encode(), C.byref(row))
            records.append((name, row))
        def setup(state):
            memory = bytearray(0x114)
            memory[0x8c:0xac] = be(state.current)
            u.mem_write(0x60000000, bytes(memory))
        def desire(row):
            u.mem_write(0x60001000, be(row.data[:3]))
            u.mem_write(0x60001100, be(row.data[5:]))
            u.reg_write(R.UC_PPC_REG_3, 0x60000000)
            u.reg_write(R.UC_PPC_REG_4, 0x60001000)
            u.reg_write(R.UC_PPC_REG_5, 0x60001100)
            u.reg_write(R.UC_PPC_REG_6, row.periods)
            for n, value in enumerate((row.data[3], row.data[4], row.seconds, row.damping), 1):
                ref.putfloating(n, value)
            u.reg_write(R.UC_PPC_REG_1, 0x7000ff00)
            u.reg_write(R.UC_PPC_REG_LR, 0x6000fff0)
            u.emu_start(0x80078bc8, 0x6000fff0, count=2000)
            assert u.reg_read(R.UC_PPC_REG_PC) == 0x6000fff0
        def compare(state, context):
            actual = bytes(u.mem_read(0x6000008c, 0x88))
            expected = (be(state.current)+bytes(4)+be(state.start)+bytes(4)+
                        be(state.goal)+bytes(16)+be([state.damping])+
                        struct.pack('>i', state.periods)+be([state.elapsed, state.duration]))
            # Start/current/goal include a 4-byte alignment slot in the GC object.
            if actual != expected:
                diffs = [(hex(i+0x8c), actual[i:i+4].hex(), expected[i:i+4].hex())
                         for i in range(0, len(actual), 4) if actual[i:i+4] != expected[i:i+4]]
                raise AssertionError((context, diffs[:10]))
            assert struct.unpack('>I', bytes(u.mem_read(0x60000080, 4)))[0] == state.mode
        count = interruptions = 0
        rng = random.Random(0x80078288)
        for ai, (aname, a) in enumerate(records):
            for bi, (bname, b) in enumerate(records):
                s = State()
                assert lib.mw_frontend_camera_start(C.byref(s), C.byref(a))
                setup(s)
                desire(b)
                assert lib.mw_frontend_camera_desire(C.byref(s), C.byref(b))
                compare(s, (aname, bname, 'desire'))
                for tick in range(110):
                    # Interruption while between authored camera endpoints.
                    if tick == 9 and (ai+bi)%3 == 0:
                        row = records[rng.randrange(len(records))][1]
                        desire(row)
                        assert lib.mw_frontend_camera_desire(C.byref(s), C.byref(row))
                        compare(s, (aname, bname, tick, 'interrupt'))
                        interruptions += 1
                    dt = C.c_float((0, 1/120, 1/60, 1/30, .1)[(tick+ai+bi)%5]).value
                    if s.mode != 2:
                        u.reg_write(R.UC_PPC_REG_3, 0x60000000)
                        u.reg_write(R.UC_PPC_REG_1, 0x7000ff00)
                        ref.putfloating(1, dt)
                        u.emu_start(0x80078288, 0x800786fc, count=10000)
                        assert u.reg_read(R.UC_PPC_REG_PC) == 0x800786fc
                    assert lib.mw_frontend_camera_step(C.byref(s), dt)
                    compare(s, (aname, bname, tick))
                    count += 1
        # Every byte, all truncations and CRC-valid corruptions must reject
        # without replacing an already opened pack or mutating state.
        bad_count = 0
        old = bytes(pack)
        for i in range(len(blob)):
            changed = bytearray(blob); changed[i] ^= 1
            data = C.create_string_buffer(bytes(changed))
            assert not lib.mw_frontend_camera_open(C.byref(pack), data, len(blob))
            assert bytes(pack) == old
            bad_count += 1
        for size in range(len(blob)):
            assert not lib.mw_frontend_camera_open(C.byref(pack), buf, size)
            assert bytes(pack) == old
            bad_count += 1
        for offset, word in ((192+48, 0x7fc00000), (192+56, 0), (192+80, 0xbf800000),
                             (192+88, 33), (40, 0), (192+92, 0), (28, 1)):
            changed = bytearray(blob); struct.pack_into('<I', changed, offset, word)
            struct.pack_into('<I', changed, 12, zlib.crc32(changed[16:]))
            data = C.create_string_buffer(bytes(changed))
            assert not lib.mw_frontend_camera_open(C.byref(pack), data, len(blob))
            assert bytes(pack) == old
            bad_count += 1
        for dt in (-1, float('nan'), float('inf'), 1.01):
            before = bytes(s)
            assert not lib.mw_frontend_camera_step(C.byref(s), dt)
            assert bytes(s) == before
        return {'schema': 1, 'source_sha256': HASHES, 'camera_pairs': len(records)**2,
                'committed_steps': count, 'interruptions': interruptions, 'bit_mismatches': 0,
                'malformed_pack_cases': bad_count,
                'scope': 'Original SetDesiredOrientation and automatic state update; matrix construction, menu event policy and console frame timing are separate checks'}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--dol', type=Path, required=True)
    parser.add_argument('--reference', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    result = verify(args.dol, json.loads(args.reference.read_text()))
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(result, indent=2)+'\n')
    print(json.dumps(result))


if __name__ == '__main__':
    main()
