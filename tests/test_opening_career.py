"""Exercise the complete opening controller with the private source packet."""
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT=Path(__file__).resolve().parents[1]
class OpeningCareerTests(unittest.TestCase):
    @unittest.skipUnless(shutil.which('cc'),'host C compiler unavailable')
    def test_story_gates_and_all_starter_purchase_boundaries(self):
        fixture=Path(os.environ.get('NFSMW_OPENING_CAREER',
            '/workspace/port-research/opening-career/native-v3/opening-career.nfc'))
        if not fixture.is_file():self.skipTest('private original opening packet unavailable')
        with tempfile.TemporaryDirectory() as td:
            binary=Path(td)/'opening'
            subprocess.run(['cc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror',
                '-fsanitize=address,undefined','-fno-omit-frame-pointer','-I'+str(ROOT/'include'),
                str(ROOT/'tests/test_opening_career.c'),str(ROOT/'source_bmw/mw_career.c'),
                '-lm','-o',str(binary)],check=True)
            subprocess.run([str(binary),str(fixture)],check=True)
