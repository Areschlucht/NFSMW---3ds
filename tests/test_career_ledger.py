import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest
ROOT=Path(__file__).resolve().parents[1]
FIXTURE=Path(os.environ.get('NFSMW_CAREER_PROGRESSION','/workspace/port-research/career-progression/native-v1/career-progression.ncp'))
class CareerLedgerTests(unittest.TestCase):
 @unittest.skipUnless(shutil.which('cc'),'host C compiler unavailable')
 def test_alias_results_source_gates_and_reward_flow(self):
  if not FIXTURE.is_file():self.skipTest('private source progression fixture unavailable')
  with tempfile.TemporaryDirectory() as directory:
   executable=Path(directory)/'ledger-test'
   subprocess.run(['cc','-std=c11','-O1','-Wall','-Wextra','-Werror','-I'+str(ROOT/'include'),str(ROOT/'tests/test_career_ledger.c'),str(ROOT/'source_bmw/mw_career_ledger.c'),str(ROOT/'source_bmw/mw_career_progression.c'),'-o',str(executable)],check=True)
   subprocess.run([str(executable),str(FIXTURE)],check=True)
if __name__=='__main__':unittest.main()
