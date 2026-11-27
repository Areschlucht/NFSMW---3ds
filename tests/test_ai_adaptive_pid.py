import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
class AdaptivePIDTests(unittest.TestCase):
    @unittest.skipUnless(shutil.which('cc'),'host compiler unavailable')
    def test_owned_source_history_and_atomic_updates(self):
        with tempfile.TemporaryDirectory() as td:
            exe=Path(td)/'pid'
            subprocess.run(['cc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror',
                '-ffp-contract=off','-fsanitize=address,undefined','-fno-omit-frame-pointer',
                '-I'+str(ROOT/'include'),str(ROOT/'source_bmw/mw_ai_adaptive_pid.c'),
                str(ROOT/'tests/test_ai_adaptive_pid.c'),'-lm','-o',str(exe)],check=True)
            subprocess.run([str(exe)],check=True)
if __name__=='__main__':unittest.main()
