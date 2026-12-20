"""Run patrol phase transitions on the host, with optional private profiles."""
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


class PatrolStateTests(unittest.TestCase):
    @unittest.skipUnless(shutil.which('cc'), 'host compiler unavailable')
    def test_patrol_phases(self):
        pack = Path(os.environ.get(
            'NFSMW_PURSUIT_OWNER_PACK', ROOT.parent / 'port-research/pursuit-progress/owner.npo'))
        with tempfile.TemporaryDirectory() as td:
            exe = Path(td) / 'patrol'
            subprocess.run([
                'cc', '-std=c11', '-O1', '-g', '-Wall', '-Wextra', '-Werror',
                '-ffp-contract=off', '-fsanitize=address,undefined', '-fno-sanitize-recover=all',
                '-Iinclude', 'source_bmw/mw_patrol_state.c', 'source_bmw/mw_pursuit_owner.c',
                'source_bmw/mw_gekko_math.c', 'tests/test_patrol_state.c', '-lm', '-o', exe
            ], cwd=ROOT, check=True)
            subprocess.run([exe, pack] if pack.is_file() else [exe], check=True)


    @unittest.skipUnless(shutil.which('cc'), 'host compiler unavailable')
    def test_patrol_cars(self):
        road = Path(os.environ.get(
            'NFSMW_ROAD_NETWORK', ROOT / 'dist/career-integration-install/3ds/nfsmw-rockport/road-network.mwt'))
        if not road.is_file():
            self.skipTest('private road network unavailable')
        with tempfile.TemporaryDirectory() as td:
            exe = Path(td) / 'cars'
            subprocess.run([
                'cc', '-std=c11', '-O1', '-g', '-Wall', '-Wextra', '-Werror',
                '-ffp-contract=off', '-fsanitize=address,undefined', '-fno-sanitize-recover=all',
                '-Iinclude', 'source_bmw/mw_patrol_cars.c', 'source_bmw/mw_traffic.c',
                'source_bmw/driving_controller.c', 'tests/test_patrol_cars.c', '-lm', '-o', exe
            ], cwd=ROOT, check=True)
            subprocess.run([exe, road], check=True)


if __name__ == '__main__':
    unittest.main()
