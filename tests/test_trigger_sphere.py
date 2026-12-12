from pathlib import Path
import subprocess
import tempfile
import unittest
ROOT=Path(__file__).resolve().parents[1]
class TriggerSphereTests(unittest.TestCase):
    def test_original_sphere_geometry_boundaries_and_errors(self):
        with tempfile.TemporaryDirectory() as td:
            binary=Path(td)/'trigger'
            subprocess.run(['cc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror',
                '-ffp-contract=off','-fsanitize=address,undefined','-fno-omit-frame-pointer',
                '-I'+str(ROOT/'include'),str(ROOT/'tests/test_trigger_sphere.c'),
                str(ROOT/'source_bmw/mw_trigger_sphere.c'),str(ROOT/'source_bmw/mw_gekko_math.c'),
                '-lm','-o',str(binary)],check=True)
            subprocess.run([str(binary)],check=True)
