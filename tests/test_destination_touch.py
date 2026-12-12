from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT=Path(__file__).resolve().parents[1]
class DestinationTouchTests(unittest.TestCase):
    def test_available_destination_only(self):
        with tempfile.TemporaryDirectory() as td:
            binary=Path(td)/'destination-touch'
            subprocess.run(['cc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror',
                '-fsanitize=address,undefined','-fno-omit-frame-pointer',
                '-ffunction-sections','-fdata-sections','-Wl,--gc-sections',
                '-I'+str(ROOT/'include'),str(ROOT/'source_bmw/mw_ui.c'),
                str(ROOT/'tests/test_destination_touch.c'),'-lm','-o',str(binary)],check=True)
            subprocess.run([str(binary)],check=True)
