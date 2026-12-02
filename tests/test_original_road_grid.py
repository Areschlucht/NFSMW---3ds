from pathlib import Path
import subprocess
import tempfile
import unittest
ROOT=Path(__file__).resolve().parents[1]
class OriginalRoadGridTests(unittest.TestCase):
    def test_source_order_clamping_and_checked_borrowed_packet(self):
        with tempfile.TemporaryDirectory() as td:
            binary=Path(td)/'grid'
            subprocess.run(['cc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror','-fno-fast-math','-ffp-contract=off',
                '-fsanitize=address,undefined','-fno-omit-frame-pointer','-I'+str(ROOT/'include'),
                str(ROOT/'source_bmw/mw_original_road_grid.c'),str(ROOT/'tests/test_original_road_grid.c'),'-lm','-o',str(binary)],check=True)
            subprocess.run([str(binary)],check=True)
