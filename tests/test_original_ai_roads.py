from pathlib import Path
import subprocess
import tempfile
import unittest
ROOT=Path(__file__).resolve().parents[1]
class OriginalAIRoadsTests(unittest.TestCase):
    def test_owner_and_seek_transactions(self):
        with tempfile.TemporaryDirectory() as td:
            binary=Path(td)/'roads'
            subprocess.run(['cc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror','-fno-fast-math','-ffp-contract=off',
                '-fsanitize=address,undefined','-fno-omit-frame-pointer','-I'+str(ROOT/'include'),
                *[str(ROOT/'source_bmw'/n) for n in ('mw_original_ai_roads.c','mw_original_ai_navigation.c','mw_original_road_nav.c','mw_original_race_ai.c','mw_ai_adaptive_pid.c','mw_gekko_math.c')],
                str(ROOT/'tests/test_original_ai_roads.c'),'-lm','-o',str(binary)],check=True)
            subprocess.run([str(binary)],check=True)
