import os
from pathlib import Path
import subprocess
import tempfile
import unittest
ROOT=Path(__file__).resolve().parents[1]
PACKET=Path(os.environ.get('NFSMW_PERFORMANCE_BANK','/workspace/port-research/parts-shop/installed-bank-v1/performance-bank.npb'))
class PerformanceBankTests(unittest.TestCase):
    @unittest.skipUnless(PACKET.is_file(),'private original performance bank unavailable')
    def test_composition_crc_and_atomic_malformed_rejection(self):
        with tempfile.TemporaryDirectory() as td:
            binary=Path(td)/'bank'
            subprocess.run(['cc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror',
                            '-fsanitize=address,undefined','-fno-omit-frame-pointer','-I'+str(ROOT/'include'),
                            str(ROOT/'source_bmw/mw_performance_bank.c'),str(ROOT/'tests/test_performance_bank.c'),'-o',str(binary)],check=True)
            subprocess.run([str(binary),str(PACKET)],check=True)
