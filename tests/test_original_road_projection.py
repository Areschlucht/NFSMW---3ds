from pathlib import Path
import subprocess
import tempfile
import unittest
ROOT=Path(__file__).resolve().parents[1]
class OriginalRoadProjectionTests(unittest.TestCase):
    def test_candidate_projection_reverse_and_atomic_failure(self):
        with tempfile.TemporaryDirectory() as td:
            binary=Path(td)/'projection'
            subprocess.run(['cc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror','-fno-fast-math','-ffp-contract=off',
                '-fsanitize=address,undefined','-fno-omit-frame-pointer','-I'+str(ROOT/'include'),
                *[str(ROOT/'source_bmw'/name) for name in ('mw_original_road_projection.c','mw_original_road_nav.c','mw_original_race_ai.c','mw_ai_adaptive_pid.c','mw_gekko_math.c')],
                str(ROOT/'tests/test_original_road_projection.c'),'-lm','-o',str(binary)],check=True)
            subprocess.run([str(binary)],check=True)
