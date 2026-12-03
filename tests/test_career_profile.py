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
 Path(os.environ.get('NFSMW_SHOP_BASELINE','/workspace/port-research/parts-shop/source-baseline-v1/shop-baseline.nsb')),
 Path(os.environ.get('NFSMW_SHOP_AWARDS','/workspace/port-research/parts-shop/source-awards-v1/shop-awards.nsa')),
 Path(os.environ.get('NFSMW_SHOP_PRICES','/workspace/port-research/parts-shop/source-prices-v1/shop-prices.nsp')),
 Path(os.environ.get('NFSMW_UPGRADE_PARTS','/workspace/port-research/parts-shop/source-components-v1/upgrade-parts.nup')),
 Path(os.environ.get('NFSMW_PERFORMANCE_BANK','/workspace/port-research/parts-shop/installed-bank-v1/performance-bank.npb')),
)
class CareerProfileTests(unittest.TestCase):
 @unittest.skipUnless(shutil.which('cc'),'host C compiler unavailable')
 def test_complete_ownership_save_transaction(self):
  if not all(p.is_file() for p in FIXTURES):self.skipTest('private source career fixtures unavailable')
  with tempfile.TemporaryDirectory() as directory:
   exe=Path(directory)/'profile-test'
   modules=('mw_career','mw_career_progression','mw_career_rewards','mw_career_ledger','mw_career_garage','mw_career_profile','mw_career_rivals','mw_career_series','mw_vehicle_catalog','mw_shop_baseline','mw_shop_awards','mw_shop_prices','mw_upgrade_parts','mw_upgrade_blend','mw_performance_bank')
   subprocess.run(['cc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror','-fsanitize=address,undefined','-fno-omit-frame-pointer','-I'+str(ROOT/'include'),str(ROOT/'tests/test_career_profile.c'),*[str(ROOT/'source_bmw'/(m+'.c')) for m in modules],'-lm','-o',str(exe)],check=True)
   subprocess.run([str(exe),*map(str,FIXTURES)],check=True)
if __name__=='__main__':unittest.main()
