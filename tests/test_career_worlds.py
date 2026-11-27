"""Validate private full-tier exports with the actual native world-state reader."""
import ctypes
import hashlib
import json
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
RESEARCH = Path('/workspace/port-research')
EXPORT = RESEARCH / 'race-activation/native-all-tiers'


class State(ctypes.Structure):
    _fields_ = [('data', ctypes.c_void_p), ('bytes', ctypes.c_size_t)] + [
        (name, ctypes.c_uint32) for name in
        ('bin', 'context', 'count', 'groups_at', 'overrides_at', 'version', 'event')]


class CareerWorldTests(unittest.TestCase):
    @unittest.skipUnless(shutil.which('cc') and (EXPORT / 'manifest.json').is_file(),
                         'private full-tier exports or host compiler unavailable')
    def test_all_tiers_and_knockout_with_native_reader(self):
        manifest = json.loads((EXPORT / 'manifest.json').read_text())
        self.assertEqual(manifest['tiers'], 16)
        keys = {r['event'] for r in manifest['states']}
        self.assertEqual(len(manifest['states']), 16 * len(keys))
        ko = (RESEARCH / 'race-knockout/knockout.nkp').read_bytes()
        ko_count = struct.unpack_from('<I', ko, 16)[0]
        ko_keys = {f'{struct.unpack_from("<I", ko, 128+i*80)[0]:08x}'
                   for i in range(ko_count)}
        self.assertEqual(len(ko_keys), ko_count)
        self.assertTrue(ko_keys <= keys)
        legacy_matches = 0
        with tempfile.TemporaryDirectory() as temp:
            lib_path = Path(temp) / 'world.so'
            subprocess.run(['cc', '-shared', '-fPIC', '-O2', '-std=c11',
                            '-Wall', '-Wextra', '-Werror', '-I' + str(ROOT / 'include'),
                            str(ROOT / 'source_bmw/mw_world_state.c'), '-o', str(lib_path)], check=True)
            lib = ctypes.CDLL(str(lib_path))
            lib.mw_world_state_open.argtypes = [ctypes.POINTER(State), ctypes.c_void_p, ctypes.c_size_t]
            lib.mw_world_state_open.restype = ctypes.c_bool
            lib.mw_world_state_instance.argtypes = [ctypes.c_void_p, ctypes.c_uint32,
                                                    ctypes.c_uint32, ctypes.POINTER(ctypes.c_uint32)]
            lib.mw_world_state_instance.restype = ctypes.c_bool
            lib.mw_world_state_group.argtypes = [ctypes.c_void_p, ctypes.c_uint16]
            lib.mw_world_state_group.restype = ctypes.c_int
            for item in manifest['states']:
                raw = (EXPORT / item['path']).read_bytes()
                self.assertEqual(hashlib.sha256(raw).hexdigest(), item['sha256'])
                buf = ctypes.create_string_buffer(raw)
                state = State()
                self.assertTrue(lib.mw_world_state_open(ctypes.byref(state), buf, len(raw)))
                self.assertEqual(state.bin, int(Path(item['path']).parent.name[3:]))
                self.assertEqual(state.event, int(item['event'], 16))
                self.assertEqual(lib.mw_world_state_group(ctypes.byref(state), 0), 1)
                for index in range(state.count):
                    offset, original, expected = struct.unpack_from('<3I', raw, 640 + index*12)
                    actual = ctypes.c_uint32(0xfeedbeef)
                    self.assertTrue(lib.mw_world_state_instance(ctypes.byref(state), offset, original, ctypes.byref(actual)))
                    self.assertEqual(actual.value, expected)
                    # A different source revision must not apply an override.
                    self.assertFalse(lib.mw_world_state_instance(ctypes.byref(state), offset, original ^ 1, ctypes.byref(actual)))
                    self.assertEqual(actual.value, expected)
                old_dir = {1: 'native-exploration', 15: 'native-career-bin15',
                           16: 'native-career-bin16'}.get(state.bin)
                if old_dir:
                    previous = RESEARCH / 'race-activation' / old_dir / (item['event'] + '.nws')
                    if previous.exists():
                        self.assertEqual(raw, previous.read_bytes())
                        legacy_matches += 1
        self.assertGreater(legacy_matches, 0)
        print(f'World activation: {len(manifest["states"])} native snapshots, '
              f'{ko_count} KO routes across all16tiers, {legacy_matches} unchanged legacy snapshots PASS')


if __name__ == '__main__':
    unittest.main()
