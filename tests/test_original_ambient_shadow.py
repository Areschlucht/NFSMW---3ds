#!/usr/bin/env python3
"""Sanitizer tests for source shadow geometry, real query misses and rollback."""
from pathlib import Path
import subprocess
import tempfile

def main():
    root=Path(__file__).resolve().parents[1]
    with tempfile.TemporaryDirectory() as td:
        binary=Path(td)/'test-shadow'
        names=['mw_original_ambient_shadow.c','mw_original_sun.c','mw_gekko_math.c','mw_nis_director.c','mw_nis.c']
        subprocess.run(['cc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror','-pedantic','-ffp-contract=off',
            '-fsanitize=address,undefined','-fno-omit-frame-pointer','-no-pie','-I'+str(root/'include'),
            str(root/'tests/test_original_ambient_shadow.c'),*[str(root/'source_bmw'/n)for n in names],'-lm','-o',str(binary)],check=True)
        subprocess.run([str(binary)],check=True)

if __name__=='__main__':main()
