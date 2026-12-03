#!/usr/bin/env python3
"""Private source-constructor packet validation under native sanitizers."""
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT=Path(__file__).resolve().parents[1]
if __name__=='__main__':
    if len(sys.argv)!=2:raise SystemExit('Usage: test_original_car_lights.py PRIVATE_PACKET')
    with tempfile.TemporaryDirectory(prefix='nfsmw-car-light-rigs-') as td:
        out=Path(td)/'test'
        subprocess.run(['cc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror','-pedantic','-ffp-contract=off',
            '-fsanitize=address,undefined','-fno-omit-frame-pointer','-no-pie','-I'+str(ROOT/'include'),
            str(ROOT/'tests/test_original_car_lights.c'),str(ROOT/'source_bmw/mw_original_car_lights.c'),'-lm','-o',str(out)],check=True)
        subprocess.run([str(out),sys.argv[1]],check=True)
