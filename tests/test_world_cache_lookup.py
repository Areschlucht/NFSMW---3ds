import pathlib
import subprocess
import tempfile
import unittest
ROOT=pathlib.Path(__file__).resolve().parents[1]
class WorldCacheLookupTests(unittest.TestCase):
    def test_exact_first_match_and_failure_atomicity(self):
        with tempfile.TemporaryDirectory() as temporary:
            executable=pathlib.Path(temporary)/'lookup'
            subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-ffunction-sections','-fdata-sections','-I'+str(ROOT/'include'),str(ROOT/'source_bmw/mw_world_cache.c'),str(ROOT/'tests/test_world_cache_lookup.c'),'-Wl,--gc-sections','-lm','-o',str(executable)],check=True)
            subprocess.run([str(executable)],check=True)
