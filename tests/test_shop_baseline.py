from pathlib import Path
import subprocess
import tempfile
import unittest
ROOT=Path(__file__).resolve().parents[1]
class ShopBaselineTests(unittest.TestCase):
    def test_packet_order_duplicate_zero_and_atomic_rejection(self):
        with tempfile.TemporaryDirectory() as td:
            binary=Path(td)/'baseline'
            subprocess.run(['cc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror',
                            '-fsanitize=address,undefined','-fno-omit-frame-pointer','-I'+str(ROOT/'include'),
                            str(ROOT/'source_bmw/mw_shop_baseline.c'),str(ROOT/'source_bmw/mw_shop_prices.c'),
                            str(ROOT/'tests/test_shop_baseline.c'),'-lm','-o',str(binary)],check=True)
            subprocess.run([str(binary)],check=True)
