#!/usr/bin/env python3
"""ASan/UBSan replay of private source local-context comparisons."""
from pathlib import Path
import subprocess
import sys
import tempfile
ROOT=Path(__file__).resolve().parents[1]
if __name__=='__main__':
 if len(sys.argv)!=2:raise SystemExit('Usage: test_car_harmonic_context.py PRIVATE_NHC')
 with tempfile.TemporaryDirectory(prefix='nfsmw-car-context-')as td:
  binary=Path(td)/'test'
  subprocess.run(['cc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror','-pedantic','-ffp-contract=off','-fsanitize=address,undefined','-fno-omit-frame-pointer','-no-pie','-I'+str(ROOT/'include'),str(ROOT/'tests/test_car_harmonic_context.c'),str(ROOT/'source_bmw/mw_car_harmonic_context.c'),str(ROOT/'source_bmw/mw_gekko_math.c'),'-lm','-o',str(binary)],check=True)
  subprocess.run([str(binary),sys.argv[1]],check=True)
