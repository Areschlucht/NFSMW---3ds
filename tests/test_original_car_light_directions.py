#!/usr/bin/env python3
"""Validate the private whole-original elSetupLights result packet."""
from pathlib import Path
import subprocess
import sys
import tempfile
ROOT=Path(__file__).resolve().parents[1]
if __name__=='__main__':
    if len(sys.argv)!=2:raise SystemExit('Usage: test_original_car_light_directions.py PRIVATE_PACKET')
    with tempfile.TemporaryDirectory(prefix='nfsmw-car-light-directions-') as td:
        binary=Path(td)/'test'
        subprocess.run(['cc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror','-pedantic','-ffp-contract=off','-fsanitize=address,undefined','-no-pie','-fno-omit-frame-pointer','-I'+str(ROOT/'include'),str(ROOT/'tests/test_original_car_light_directions.c'),str(ROOT/'source_bmw/mw_original_car_light_directions.c'),'-lm','-o',str(binary)],check=True)
        subprocess.run([str(binary),sys.argv[1]],check=True)
