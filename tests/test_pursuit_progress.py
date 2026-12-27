import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest
ROOT=Path(__file__).resolve().parents[1]
class PursuitProgressTests(unittest.TestCase):
    @unittest.skipUnless(shutil.which('cc'),'host compiler unavailable')
    def test_source_events_profile_credit_and_persistent_latches(self):
        pack=Path(os.environ.get('NFSMW_PURSUIT_PROGRESS_PACK','/workspace/port-research/pursuit-progress/progress-v2.npm'))
        if not pack.is_file():self.skipTest('set NFSMW_PURSUIT_PROGRESS_PACK to private source-bound NPM1/v2')
        with tempfile.TemporaryDirectory() as td:
            exe=Path(td)/'progress'
            subprocess.run(['cc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror','-ffp-contract=off',
                '-fsanitize=address,undefined','-fno-omit-frame-pointer','-I'+str(ROOT/'include'),
                str(ROOT/'source_bmw/mw_pursuit_progress.c'),str(ROOT/'tests/test_pursuit_progress.c'),
                '-lm','-o',str(exe)],check=True)
            subprocess.run([str(exe),str(pack)],check=True)
    @unittest.skipUnless(shutil.which('cc'),'host compiler unavailable')
    def test_runtime_journal_failure_recovery_and_real_trap(self):
        pack=Path(os.environ.get('NFSMW_PURSUIT_PROGRESS_PACK','/workspace/port-research/pursuit-progress/progress-v2.npm'))
        if not pack.is_file():self.skipTest('set NFSMW_PURSUIT_PROGRESS_PACK to private source-bound NPM1/v2')
        with tempfile.TemporaryDirectory() as td:
            shutil.copyfile(pack,Path(td)/'pursuit-progress.npm');exe=Path(td)/'runtime'
            subprocess.run(['cc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror','-ffp-contract=off',
                '-fsanitize=address,undefined','-fno-omit-frame-pointer','-DROOT="'+td+'/"','-I'+str(ROOT/'include'),
                str(ROOT/'source_bmw/mw_pursuit_progress.c'),str(ROOT/'tests/test_pursuit_runtime.c'),
                '-ffunction-sections','-Wl,--gc-sections',str(ROOT/'source_bmw/mw_career_profile.c'),
                str(ROOT/'source_bmw/mw_alias_files.c'),str(ROOT/'source_bmw/mw_alias.c'),
                '-lm','-o',str(exe)],check=True)
            subprocess.run([str(exe)],check=True)
if __name__=='__main__':unittest.main()
