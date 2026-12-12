#!/usr/bin/env python3
"""Exercise native reciprocal bit boundaries under sanitizers."""
from pathlib import Path
import subprocess
import tempfile
ROOT=Path(__file__).resolve().parents[1]
if __name__=='__main__':
    with tempfile.TemporaryDirectory(prefix='nfsmw-reciprocal-edges-') as td:
        binary=Path(td)/'test'
        subprocess.run(['cc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror','-pedantic','-fsanitize=address,undefined','-fno-omit-frame-pointer','-no-pie','-I'+str(ROOT/'include'),str(ROOT/'tests/test_gekko_reciprocal.c'),str(ROOT/'source_bmw/mw_gekko_reciprocal.c'),'-o',str(binary)],check=True)
        subprocess.run([str(binary)],check=True)
