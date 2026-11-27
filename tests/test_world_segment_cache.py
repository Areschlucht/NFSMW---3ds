import pathlib
import subprocess
import tempfile
import unittest
ROOT=pathlib.Path(__file__).resolve().parents[1]
class WorldSegmentCacheTests(unittest.TestCase):
 def test_admission_order_and_rollback(self):
  with tempfile.TemporaryDirectory() as temporary:
   executable=pathlib.Path(temporary)/'segment'
   subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-ffp-contract=off','-ffunction-sections','-fdata-sections','-I'+str(ROOT/'include'),*[str(ROOT/'source_bmw'/x) for x in ['mw_world_cache.c','mw_world_segment_cache.c','mw_gekko_math.c']],str(ROOT/'tests/test_world_segment_cache.c'),'-Wl,--gc-sections','-lm','-o',str(executable)],check=True)
   subprocess.run([str(executable)],check=True)
