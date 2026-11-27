import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
class OriginalRoadNavTests(unittest.TestCase):
    @unittest.skipUnless(shutil.which('cc'),'host compiler unavailable')
    def test_cookie_continuations_and_atomic_route_failure(self):
        with tempfile.TemporaryDirectory() as directory:
            executable=Path(directory)/'road-nav'
            subprocess.run(['cc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror','-fno-fast-math','-ffp-contract=off','-fsanitize=address,undefined','-fno-omit-frame-pointer','-I'+str(ROOT/'include'),*[str(ROOT/'source_bmw'/n) for n in ('mw_original_road_nav.c','mw_original_race_ai.c','mw_ai_adaptive_pid.c','mw_gekko_math.c')],str(ROOT/'tests/test_original_road_nav.c'),'-lm','-o',str(executable)],check=True)
            subprocess.run([str(executable)],check=True)
if __name__=='__main__':unittest.main()
