#!/usr/bin/env python3
"""Run original-instruction-derived harmonic channel fixtures with sanitizers."""
from pathlib import Path
import subprocess
import sys
import tempfile
ROOT=Path(__file__).resolve().parents[1]
if __name__=='__main__':
    if len(sys.argv)!=2:raise SystemExit('Usage: test_original_car_harmonic.py PRIVATE_NHQ_FIXTURE')
    with tempfile.TemporaryDirectory(prefix='nfsmw-car-harmonic-') as td:
        binary=Path(td)/'test'
        subprocess.run(['cc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror','-pedantic','-ffp-contract=off','-fsanitize=address,undefined','-fno-omit-frame-pointer','-no-pie','-I'+str(ROOT/'include'),str(ROOT/'tests/test_original_car_harmonic.c'),*[str(ROOT/'source_bmw'/f)for f in('mw_original_car_harmonic.c','mw_gekko_math.c','mw_gekko_reciprocal.c')],'-lm','-o',str(binary)],check=True)
        subprocess.run([str(binary),sys.argv[1]],check=True)
