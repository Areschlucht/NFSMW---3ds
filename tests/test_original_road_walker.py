from pathlib import Path
import subprocess
import tempfile
import unittest
ROOT=Path(__file__).resolve().parents[1]
class OriginalRoadWalkerTests(unittest.TestCase):
    def test_real_grid_projection_traversal_and_workspace_rejection(self):
        fixtures=[Path('/workspace/port-research/race-ai')/name for name in ('original-road-network.nrn','original-road-grid.nrg')]
        if not all(p.is_file() for p in fixtures):self.skipTest('private original road fixtures unavailable')
        with tempfile.TemporaryDirectory() as td:
            binary=Path(td)/'walker'
            modules=('mw_original_road_walker','mw_original_road_grid','mw_original_road_projection','mw_original_ai_roads','mw_original_ai_navigation','mw_original_road_nav','mw_original_race_ai','mw_ai_adaptive_pid','mw_gekko_math')
            subprocess.run(['cc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror','-fno-fast-math','-ffp-contract=off',
                '-fsanitize=address,undefined','-fno-omit-frame-pointer','-I'+str(ROOT/'include'),
                *[str(ROOT/'source_bmw'/(name+'.c')) for name in modules],str(ROOT/'tests/test_original_road_walker.c'),'-lm','-o',str(binary)],check=True)
            subprocess.run([str(binary),*map(str,fixtures)],check=True)
