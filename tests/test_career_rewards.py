import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest
ROOT=Path(__file__).resolve().parents[1]
FIXTURE=Path(os.environ.get('NFSMW_CAREER_REWARDS','/workspace/port-research/career-rewards/native-v1/career-rewards.nrp'))
class CareerRewardsTests(unittest.TestCase):
 @unittest.skipUnless(shutil.which('cc'),'host C compiler unavailable')
 def test_source_offer_choice_effects_and_persistence(self):
  if not FIXTURE.is_file():self.skipTest('private source reward fixture unavailable')
  with tempfile.TemporaryDirectory() as directory:
   exe=Path(directory)/'rewards-test'
   subprocess.run(['cc','-std=c11','-O1','-Wall','-Wextra','-Werror','-I'+str(ROOT/'include'),str(ROOT/'tests/test_career_rewards.c'),str(ROOT/'source_bmw/mw_career_rewards.c'),'-o',str(exe)],check=True)
   subprocess.run([str(exe),str(FIXTURE)],check=True)
if __name__=='__main__':unittest.main()
