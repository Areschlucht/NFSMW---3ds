#!/usr/bin/env python3
"""ASan/UBSan SDK-boundary tests; GPU pixel arithmetic has a separate probe."""
from pathlib import Path
import subprocess
import tempfile

if __name__=='__main__':
    root=Path(__file__).resolve().parents[1]
    with tempfile.TemporaryDirectory() as td:
        binary=Path(td)/'test-opaque-car-material'
        subprocess.run(['cc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror','-pedantic',
            '-fsanitize=address,undefined','-fno-omit-frame-pointer','-no-pie','-I'+str(root/'tests/opaque_car_material_mock'),
            '-I'+str(root/'include'),str(root/'tests/test_opaque_car_material_render.c'),
            str(root/'source_rockport/mw_opaque_car_material_render.c'),'-lm','-o',str(binary)],check=True)
        subprocess.run([str(binary)],check=True)
