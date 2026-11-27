import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest
ROOT=Path(__file__).resolve().parents[1]
FIXTURES=(
 Path(os.environ.get('NFSMW_OPENING_CAREER','/workspace/port-research/opening-career/native-v3/opening-career.nfc')),
 Path(os.environ.get('NFSMW_CAREER_PROGRESSION','/workspace/port-research/career-progression/native-v1/career-progression.ncp')),
 Path(os.environ.get('NFSMW_CAREER_REWARDS','/workspace/port-research/career-rewards/native-v1/career-rewards.nrp')),
 Path(os.environ.get('NFSMW_VEHICLE_CATALOG','/workspace/port-research/all-native-cars/v7/catalog.nvc')),
 Path(os.environ.get('NFSMW_CAREER_RIVALS','/workspace/port-research/career-rivals/native-v1/career-rivals.ncb')),
 Path(os.environ.get('NFSMW_CAREER_SERIES','/workspace/port-research/career-series/native-v1/career-series.nch')),
)
class CareerProfileTests(unittest.TestCase):
 @unittest.skipUnless(shutil.which('cc'),'host C compiler unavailable')
 def test_complete_ownership_save_transaction(self):
  if not all(p.is_file() for p in FIXTURES):self.skipTest('private source career fixtures unavailable')
  with tempfile.TemporaryDirectory() as directory:
   exe=Path(directory)/'profile-test'
   modules=('mw_career','mw_career_progression','mw_career_rewards','mw_career_ledger','mw_career_garage','mw_career_profile','mw_career_rivals','mw_career_series','mw_vehicle_catalog')
   subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-I'+str(ROOT/'include'),str(ROOT/'tests/test_career_profile.c'),*[str(ROOT/'source_bmw'/(m+'.c')) for m in modules],'-lm','-o',str(exe)],check=True)
   subprocess.run([str(exe),*map(str,FIXTURES)],check=True)
if __name__=='__main__':unittest.main()
