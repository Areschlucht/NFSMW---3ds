#!/usr/bin/env python3
"""ASan/UBSan original projected-shadow producer using private source profile."""
from pathlib import Path
import subprocess
import sys
import tempfile
def main(profile):
    root=Path(__file__).resolve().parents[1]
    with tempfile.TemporaryDirectory()as td:
        binary=Path(td)/'projected-shadow-test'
        sources=('mw_original_projected_shadow.c','mw_original_ambient_shadow.c','mw_original_sun.c','mw_gekko_math.c','mw_nis_director.c','mw_nis.c')
        subprocess.run(['cc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror','-pedantic','-ffp-contract=off',
            '-fsanitize=address,undefined','-fno-omit-frame-pointer','-no-pie','-I'+str(root/'include'),
            str(root/'tests/test_original_projected_shadow.c'),*[str(root/'source_bmw'/f)for f in sources],'-lm','-o',str(binary)],check=True)
        subprocess.run([str(binary),str(profile)],check=True)
if __name__=='__main__':
    if len(sys.argv)!=2:raise SystemExit('Usage: test_original_projected_shadow.py PRIVATE_projected-shadow.nkp')
    main(Path(sys.argv[1]))
