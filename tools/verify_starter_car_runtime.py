#!/usr/bin/env python3
"""Exercise the five opening player profiles against a private staged install.

This verifies native loading/physics execution and observable motion. It is not
a whole-car trajectory comparison with original hardware or gameplay.
"""
import argparse
import json
from pathlib import Path
import subprocess
from verify_driving_world import source_modules

ROOT=Path(__file__).resolve().parents[1]
PROFILES=('m3gtre46careerstart','cobaltss','gti','is300','punto')

def verify(args):
    args.output.mkdir(parents=True,exist_ok=True)
    bindings=json.loads((args.root/'physics/vehicle-bindings.json').read_text())['profiles']
    binary=args.output/'starter-cars'
    modules=source_modules()+[ROOT/'source_bmw/mw_driving_app.c',ROOT/'source_bmw/mw_story_services.c']
    flags=['-O1','-g','-fsanitize=address,undefined','-fno-omit-frame-pointer'] if args.sanitize else ['-O2']
    subprocess.run(['cc','-std=c11',*flags,'-Wall','-Wextra','-Werror','-fno-fast-math','-ffp-contract=off',
                    '-ffunction-sections','-fdata-sections','-I'+str(ROOT/'include'),
                    *[str(p) for p in modules],str(ROOT/'tests/test_driving_app.c'),
                    '-Wl,--gc-sections','-lm','-o',str(binary)],check=True)
    reports={}
    for profile in PROFILES:
        row=bindings[profile]
        result=subprocess.run([str(binary),str(args.root),str(args.root/'world.nwc'),str(args.activation),
                               profile,row['collision_file'][:-4],row['physical_key'],row['collision_model_key']],
                              text=True,capture_output=True,check=True)
        report=json.loads(result.stdout)
        if report['ticks']!=1560 or report['maximum_speed_mps']<=1 or report['maximum_displacement_m']<=5:
            raise ValueError('Starter profile did not execute meaningful driving: '+profile)
        reports[profile]=dict(report,physical_key=row['physical_key'],collision_model_key=row['collision_model_key'])
    report={'profiles':reports,'sanitize':args.sanitize,
            'limits':['Actual staged source-profile and native runtime checks; not 1:1 original trajectory validation',
                      'Scripted throttle/brake/steer/handbrake at original opening spawn; not human gameplay acceptance',
                      'Purchase/save/UI integration and upgraded presets are separate']}
    (args.output/'report.json').write_text(json.dumps(report,indent=2)+'\n')
    return report

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    for name in ('root','activation','output'):parser.add_argument('--'+name,type=Path,required=True)
    parser.add_argument('--sanitize',action='store_true')
    args=parser.parse_args();print(json.dumps(verify(args),indent=2))
