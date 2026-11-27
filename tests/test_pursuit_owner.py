from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest
ROOT=Path(__file__).resolve().parents[1]
class PursuitOwnerTests(unittest.TestCase):
    @unittest.skipUnless(shutil.which('cc'),'host compiler unavailable')
    def test_actual_owner_observations_and_source_transitions(self):
        with tempfile.TemporaryDirectory() as td:
            exe=Path(td)/'owner'
            subprocess.run(['cc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror','-ffp-contract=off',
                '-fsanitize=address,undefined','-fno-omit-frame-pointer','-I'+str(ROOT/'include'),
                str(ROOT/'source_bmw/mw_pursuit_owner.c'),str(ROOT/'tests/test_pursuit_owner.c'),'-lm','-o',str(exe)],check=True)
            subprocess.run([str(exe)],check=True)
if __name__=='__main__':unittest.main()
