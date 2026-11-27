import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest
ROOT=Path(__file__).resolve().parents[1]
class KnockoutSessionTests(unittest.TestCase):
    @unittest.skipUnless(shutil.which('cc'),'host compiler unavailable')
    def test_actual_native_controllers_and_source_parameters(self):
        pack=Path(os.environ.get('NFSMW_KNOCKOUT_PACK','/workspace/port-research/race-knockout/knockout.nkp'))
        if not pack.is_file():self.skipTest('set NFSMW_KNOCKOUT_PACK to private source-bound NKP1')
        modules=('mw_playable_race','mw_race_countdown','mw_race_knockout','mw_race_session',
            'mw_race_progress','mw_event_catalog','mw_alias','mw_story_tutorial','mw_race_ai')
        with tempfile.TemporaryDirectory() as td:
            exe=Path(td)/'knockout-session'
            subprocess.run(['cc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror','-ffp-contract=off',
                '-fsanitize=address,undefined','-fno-omit-frame-pointer','-ffunction-sections','-fdata-sections',
                '-I'+str(ROOT/'include'),*[str(ROOT/'source_bmw'/(m+'.c')) for m in modules],
                str(ROOT/'tests/test_knockout_session.c'),'-Wl,--gc-sections','-lm','-o',str(exe)],check=True)
            subprocess.run([str(exe),str(pack)],check=True)
if __name__=='__main__':unittest.main()
