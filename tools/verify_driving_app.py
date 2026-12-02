#!/usr/bin/env python3
"""Validate actual source player adapter against the exact private staged ROOT."""
import argparse
import json
from pathlib import Path
import subprocess
from verify_driving_world import source_modules
ROOT = Path(__file__).resolve().parents[1]
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--root',type=Path,required=True)
    p.add_argument('--world',type=Path,required=True)
    p.add_argument('--activation',type=Path,required=True)
    p.add_argument('--profile',default='m3gtre46careerstart')
    p.add_argument('--output',type=Path,required=True)
    p.add_argument('--sanitize',action='store_true')
    p.add_argument('--memory-profile',action='store_true',help='Admit complete source profile bytes in memory and release them before simulation')
    a=p.parse_args();a.output.mkdir(parents=True,exist_ok=True)
    bindings=json.loads((a.root/'physics/vehicle-bindings.json').read_text())['profiles']
    row=bindings[a.profile]
    modules=source_modules()+[ROOT/'source_bmw/mw_driving_app.c',ROOT/'source_bmw/mw_story_services.c']
    tag=('-sanitize' if a.sanitize else '')+('-memory' if a.memory_profile else '')
    executable=a.output/('app'+tag)
    flags=['-O1','-g','-fsanitize=address,undefined','-fno-omit-frame-pointer'] if a.sanitize else ['-O2']
    subprocess.run(['cc','-std=c11',*flags,'-Wall','-Wextra','-Werror','-fno-fast-math','-ffp-contract=off',
        '-ffunction-sections','-fdata-sections','-I'+str(ROOT/'include'),*[str(x) for x in modules],
        str(ROOT/'tests/test_driving_app.c'),'-Wl,--gc-sections','-lm','-o',str(executable)],check=True)
    result=subprocess.run([str(executable),str(a.root),str(a.world),str(a.activation),a.profile,
        row['collision_file'][:-4],row['physical_key'],row['collision_model_key'],*(['--memory-profile'] if a.memory_profile else [])],text=True,capture_output=True)
    if result.returncode:raise RuntimeError(result.stderr+result.stdout)
    report=json.loads(result.stdout);report['profile']=a.profile
    (a.output/('report'+tag+'.json')).write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))
if __name__=='__main__':main()
