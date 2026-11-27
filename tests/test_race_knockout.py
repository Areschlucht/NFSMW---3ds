import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
class RaceKnockoutTests(unittest.TestCase):
    @unittest.skipUnless(shutil.which('cc'),'host C compiler unavailable')
    def test_admitted_lap_elimination_and_timers(self):
        with tempfile.TemporaryDirectory() as td:
            exe=Path(td)/'knockout'
            subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror',
                '-ffp-contract=off','-I'+str(ROOT/'include'),
                str(ROOT/'source_bmw/mw_race_knockout.c'),str(ROOT/'tests/test_race_knockout.c'),
                '-lm','-o',str(exe)],check=True)
            subprocess.run([str(exe)],check=True)
if __name__=='__main__':unittest.main()
