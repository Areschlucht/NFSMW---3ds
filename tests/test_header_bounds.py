#!/usr/bin/env python3
"""ASan/UBSan source header sidecars: python tests/test_header_bounds.py DIRECTORY."""
from pathlib import Path
import subprocess
import sys
import tempfile

def main(directory):
    root=Path(__file__).resolve().parents[1]
    models=('BMWM3GTRE46','COBALTSS','GTI','IS300','PUNTO')
    with tempfile.TemporaryDirectory() as td:
        binary=Path(td)/'test-header-bounds'
        subprocess.run(['cc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror','-pedantic',
            '-fsanitize=address,undefined','-fno-omit-frame-pointer','-no-pie','-I'+str(root/'include'),
            str(root/'tests/test_header_bounds.c'),str(root/'source_bmw/mw_header_bounds.c'),'-lm','-o',str(binary)],check=True)
        subprocess.run([str(binary),*[str(Path(directory).resolve()/m/'body.nhb')for m in models]],check=True)
if __name__=='__main__':
    if len(sys.argv)!=2:raise SystemExit(__doc__)
    main(sys.argv[1])
