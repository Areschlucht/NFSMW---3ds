import hashlib
import importlib
from pathlib import Path
import sys
import unittest
ROOT=Path(__file__).resolve().parents[1]
PRIVATE=Path('/workspace/port-research')
GAMEPLAY=PRIVATE/'whole-game-metadata-20261103/GLOBAL-GAMEPLAY-at267364352.BIN'
CATALOG=PRIVATE/'race-story/catalog.json'
SCRIPTS=PRIVATE/'opening-career/decoded-scripts.json'
sys.path.insert(0,str(ROOT/'tools'))
class CareerSeriesTests(unittest.TestCase):
 @unittest.skipUnless(all(p.is_file() for p in (GAMEPLAY,CATALOG,SCRIPTS)),'private source career fixtures unavailable')
 def test_original_done_instructions_against_native_context_transitions(self):
  import json
  m=importlib.import_module('career_series_source');gameplay=GAMEPLAY.read_bytes();self.assertEqual(hashlib.sha256(gameplay).hexdigest(),m.GAMEPLAY_SHA)
  raw,rows,_=m.export(json.loads(CATALOG.read_text()),gameplay);prototype,_=m.script(json.loads(SCRIPTS.read_text()),gameplay)
  self.assertEqual(dict(rows)[0xdcb04c3e],0x5a736888)
  self.assertEqual(dict(rows)[0x5a736888],0)
  self.assertEqual(m.verify(raw,rows,prototype),len(rows)*8)
if __name__=='__main__':unittest.main()
