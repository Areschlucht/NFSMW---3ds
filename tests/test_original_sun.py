#!/usr/bin/env python3
"""Private source NSU1 fixture: python tests/test_original_sun.py sun.nsu."""
from pathlib import Path
import subprocess
import sys
import tempfile

def main(packet):
    root=Path(__file__).resolve().parents[1]
    with tempfile.TemporaryDirectory() as td:
        binary=Path(td)/'test-sun'
        subprocess.run(['cc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror','-pedantic','-ffp-contract=off',
            '-fsanitize=address,undefined','-fno-omit-frame-pointer','-no-pie','-I'+str(root/'include'),
            str(root/'tests/test_original_sun.c'),str(root/'source_bmw/mw_original_sun.c'),
            str(root/'source_bmw/mw_gekko_math.c'),'-lm','-o',str(binary)],check=True)
        subprocess.run([str(binary),str(Path(packet).resolve())],check=True)

if __name__=='__main__':
    if len(sys.argv)!=2:raise SystemExit(__doc__)
    main(sys.argv[1])
