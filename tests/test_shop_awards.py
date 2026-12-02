from pathlib import Path
import subprocess
import tempfile
import unittest
ROOT=Path(__file__).resolve().parents[1]
class ShopAwardsTests(unittest.TestCase):
    def test_part_lookup_and_atomic_baseline_application(self):
        with tempfile.TemporaryDirectory() as td:
            binary=Path(td)/'awards'
            subprocess.run(['cc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror',
                            '-fsanitize=address,undefined','-fno-omit-frame-pointer','-I'+str(ROOT/'include'),
                            *[str(ROOT/'source_bmw'/(name+'.c')) for name in ('mw_shop_awards','mw_shop_baseline','mw_shop_prices')],
                            str(ROOT/'tests/test_shop_awards.c'),'-lm','-o',str(binary)],check=True)
            subprocess.run([str(binary)],check=True)
