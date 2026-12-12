#!/usr/bin/env python3
"""ASan/UBSan validation of the real private source-context packet."""
from pathlib import Path
import subprocess
import sys
import tempfile

if __name__=='__main__':
    if len(sys.argv)!=2:raise SystemExit('Usage: test_car_frontend_light_context.py PRIVATE/frontend-light-contexts.nfl')
    root=Path(__file__).resolve().parents[1]
    with tempfile.TemporaryDirectory() as td:
        exe=Path(td)/'frontend-context'
        subprocess.run(['cc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror','-pedantic','-fsanitize=address,undefined',
            '-fno-omit-frame-pointer','-no-pie','-I'+str(root/'include'),str(root/'tests/test_car_frontend_light_context.c'),
            str(root/'source_bmw/mw_car_frontend_light_context.c'),'-lm','-o',str(exe)],check=True)
        subprocess.run([str(exe),sys.argv[1]],check=True)
