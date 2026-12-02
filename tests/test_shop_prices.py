from pathlib import Path
import subprocess
import tempfile
import unittest
ROOT=Path(__file__).resolve().parents[1]
class ShopPricesTests(unittest.TestCase):
    def test_source_rows_quotes_and_rejection(self):
        with tempfile.TemporaryDirectory() as td:
            binary=Path(td)/'prices'
            subprocess.run(['cc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror','-ffp-contract=off',
                            '-fsanitize=address,undefined','-fno-omit-frame-pointer','-I'+str(ROOT/'include'),
                            str(ROOT/'source_bmw/mw_shop_prices.c'),str(ROOT/'tests/test_shop_prices.c'),'-lm','-o',str(binary)],check=True)
            subprocess.run([str(binary)],check=True)
