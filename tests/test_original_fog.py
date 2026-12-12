#!/usr/bin/env python3
"""Native fog setup lifetime/input contracts, with no private asset fixture."""
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT=Path(__file__).resolve().parents[1]
class OriginalFogTest(unittest.TestCase):
    def test_native_fog_parameters(self):
        with tempfile.TemporaryDirectory(prefix='nfsmw-original-fog-test-')as tmp:
            binary=Path(tmp)/'test'
            subprocess.run(['cc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror','-pedantic','-ffp-contract=off',
                '-fsanitize=address,undefined','-fno-omit-frame-pointer','-no-pie','-I'+str(ROOT/'include'),
                str(ROOT/'tests/test_original_fog.c'),str(ROOT/'source_bmw/mw_original_fog.c'),'-lm','-o',str(binary)],check=True)
            subprocess.run([str(binary)],check=True)

if __name__=='__main__':unittest.main()
