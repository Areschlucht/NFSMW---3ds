#!/usr/bin/env python3
"""NHR/native plan checks against all five private currently staged car scenes."""
from pathlib import Path
import subprocess
import sys
import tempfile

if __name__ == '__main__':
    if len(sys.argv)!=4:
        raise SystemExit('Usage: test_harmonic_mesh.py PRIVATE_NHR_DIRECTORY STAGED_RUNTIME PRIVATE_NHM')
    raw,stage,bank=map(Path,sys.argv[1:]);root=Path(__file__).resolve().parents[1]
    with tempfile.TemporaryDirectory() as td:
        binary=Path(td)/'test-harmonic-mesh'
        sources=('mw_harmonic_raw.c','mw_harmonic_mesh.c','mw_original_car_harmonic.c','mw_car_harmonic_context.c','mw_car_harmonic_materials.c','mw_gekko_math.c','mw_gekko_reciprocal.c')
        subprocess.run(['cc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror','-pedantic','-ffp-contract=off',
            '-fsanitize=address,undefined','-fno-omit-frame-pointer','-no-pie','-I'+str(root/'include'),str(root/'tests/test_harmonic_mesh.c'),
            *[str(root/'source_bmw'/p)for p in sources],'-lm','-o',str(binary)],check=True)
        for car in ('BMWM3GTRE46','COBALTSS','GTI','IS300','PUNTO'):
            assets=stage if car=='BMWM3GTRE46'else stage/'cars'/car
            subprocess.run([str(binary),str(raw/car/'body.nhr'),str(assets/'body.nfm'),str(assets/'wheels.nwa'),str(bank),str(int(car!='BMWM3GTRE46'))],check=True)
