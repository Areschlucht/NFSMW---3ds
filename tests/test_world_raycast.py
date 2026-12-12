import pathlib
import subprocess
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]

class WorldRaycastTests(unittest.TestCase):
    def test_barriers_masks_and_atomic_failure(self):
        with tempfile.TemporaryDirectory() as directory:
            binary = pathlib.Path(directory) / 'raycast'
            subprocess.run(['cc', '-std=c11', '-O1', '-g', '-Wall', '-Wextra',
                            '-Werror', '-ffp-contract=off', '-fsanitize=address,undefined',
                            '-fno-omit-frame-pointer', '-I'+str(ROOT/'include'),
                            *[str(ROOT/'source_bmw'/name) for name in
                              ('mw_world_raycast.c', 'mw_world_raycast_grid.c', 'mw_world_segment_cache.c', 'mw_world_cache.c',
                               'world_collision_query.c', 'mw_gekko_math.c')],
                            '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections',
                            str(ROOT/'tests/test_world_raycast.c'), '-lm', '-o', str(binary)], check=True)
            subprocess.run([str(binary)], check=True)
