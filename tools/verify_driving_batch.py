#!/usr/bin/env python3
"""Exercise original multi-body scheduling/pairs on actual staged car/map assets."""
import argparse
import json
from pathlib import Path
import subprocess
from verify_driving_world import ROOT,source_modules

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--root',type=Path,required=True)
    p.add_argument('--world',type=Path,required=True)
    p.add_argument('--activation',type=Path,required=True)
    p.add_argument('--reactions',type=Path,required=True)
    p.add_argument('--output',type=Path,required=True)
    p.add_argument('--sanitize',action='store_true')
    a=p.parse_args();a.output.mkdir(parents=True,exist_ok=True)
    modules=source_modules()+[ROOT/'source_bmw'/(n+'.c') for n in (
        'mw_driving_batch','mw_body_object_grid','mw_body_object_overlap','mw_body_object_geometry',
        'mw_body_object_collision','mw_body_object_react','mw_body_object_resolve','mw_body_object_modifier','mw_body_object_reactions')]
    modules=list(dict.fromkeys(modules))
    tag='-sanitize' if a.sanitize else ''
    exe=a.output/('batch'+tag)
    flags=['-O1','-g','-fsanitize=address,undefined','-fno-omit-frame-pointer'] if a.sanitize else ['-O2']
    subprocess.run(['cc','-std=c11',*flags,'-Wall','-Wextra','-Werror','-fno-fast-math','-ffp-contract=off',
        '-ffunction-sections','-fdata-sections','-I'+str(ROOT/'include'),*[str(x) for x in modules],
        str(ROOT/'tests/test_driving_batch.c'),'-Wl,--gc-sections','-lm','-o',str(exe)],check=True)
    result=subprocess.run([str(exe),str(a.root),str(a.world),str(a.activation),str(a.reactions),str(a.reactions.parent/'a6abc921.nrb')],capture_output=True,text=True)
    if result.returncode:raise RuntimeError(result.stderr+result.stdout)
    report=json.loads(result.stdout)
    (a.output/('report'+tag+'.json')).write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))
if __name__=='__main__':main()
