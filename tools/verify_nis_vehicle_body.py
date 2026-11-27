#!/usr/bin/env python3
"""Validate actual body-only NIS source profiles and shared real world reset."""
import argparse,subprocess
from pathlib import Path
from verify_driving_world import source_modules
ROOT=Path(__file__).resolve().parents[1]
def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--root',required=True,type=Path);p.add_argument('--world',required=True,type=Path);p.add_argument('--activation',required=True,type=Path);p.add_argument('--output',required=True,type=Path);p.add_argument('--sanitize',action='store_true');a=p.parse_args();a.output.mkdir(parents=True,exist_ok=True)
 modules=source_modules()+[ROOT/'source_bmw'/name for name in ['mw_driving_app.c','mw_nis_vehicle_body.c','mw_nis_vehicle_plan.c']]
 flags=['-O1','-g','-fsanitize=address,undefined','-fno-omit-frame-pointer','-no-pie'] if a.sanitize else ['-O2']
 executable=a.output/('nis-body-sanitize' if a.sanitize else 'nis-body')
 subprocess.run(['cc','-std=c11',*flags,'-Wall','-Wextra','-Werror','-fno-fast-math','-ffp-contract=off','-ffunction-sections','-fdata-sections','-I'+str(ROOT/'include'),*[str(x) for x in modules],str(ROOT/'tests/test_nis_vehicle_body.c'),'-Wl,--gc-sections','-lm','-o',str(executable)],check=True)
 subprocess.run([str(executable),str(a.root),str(a.world),str(a.activation)],check=True)
if __name__=='__main__':main()
