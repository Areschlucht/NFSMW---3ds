import pathlib
import subprocess
import tempfile
import unittest

ROOT=pathlib.Path(__file__).resolve().parents[1]
class CameraTransitionTests(unittest.TestCase):
    def test_initializers_snap_gate_and_transactional_errors(self):
        with tempfile.TemporaryDirectory() as td:
            binary=pathlib.Path(td)/'camera-transition'
            subprocess.run(['cc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror',
                '-ffp-contract=off','-fsanitize=address,undefined','-fno-omit-frame-pointer',
                '-I'+str(ROOT/'include'),str(ROOT/'source_bmw/mw_camera_transition.c'),
                str(ROOT/'source_bmw/mw_gekko_math.c'),str(ROOT/'tests/test_camera_transition.c'),
                '-lm','-o',str(binary)],check=True)
            subprocess.run([str(binary)],check=True)
