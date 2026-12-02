from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT=Path(__file__).resolve().parents[1]
class PursuitWorldRayTests(unittest.TestCase):
    def test_grid_callback_and_transactional_sight_failures(self):
        with tempfile.TemporaryDirectory() as directory:
            binary=Path(directory)/'pursuit-ray'
            names=('mw_pursuit_world_ray.c','mw_pursuit_owner.c','mw_world_raycast.c',
                   'mw_world_raycast_grid.c','mw_world_segment_cache.c','mw_world_cache.c',
                   'world_collision_query.c','mw_gekko_math.c')
            subprocess.run(['cc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror',
                '-ffp-contract=off','-fsanitize=address,undefined','-fno-omit-frame-pointer',
                '-ffunction-sections','-fdata-sections','-Wl,--gc-sections',
                '-I'+str(ROOT/'include'),*[str(ROOT/'source_bmw'/name) for name in names],
                str(ROOT/'tests/test_pursuit_world_ray.c'),'-lm','-o',str(binary)],check=True)
            subprocess.run([str(binary)],check=True)
