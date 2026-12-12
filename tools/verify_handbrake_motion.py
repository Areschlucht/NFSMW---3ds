#!/usr/bin/env python3
"""Paired native handbrake/no-handbrake trajectories on original staged roads.

Integration evidence only. A/B differences do not prove original-game parity.
"""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
from verify_driving_world import source_modules
ROOT=Path(__file__).resolve().parents[1]

def verify(args):
    args.output.mkdir(parents=True,exist_ok=True)
    binary=args.output/'handbrake-motion';bindings=json.loads((args.root/'physics/vehicle-bindings.json').read_text())['profiles']
    flags=['-O1','-g','-fsanitize=address,undefined','-fno-omit-frame-pointer','-no-pie'] if args.sanitize else ['-O2']
    modules=source_modules()+[ROOT/'source_bmw/mw_driving_app.c',ROOT/'source_bmw/mw_story_services.c']
    subprocess.run(['cc','-std=c11',*flags,'-Wall','-Wextra','-Werror','-ffp-contract=off','-fno-fast-math',
        '-ffunction-sections','-fdata-sections','-I'+str(ROOT/'include'),*[str(p) for p in modules],str(ROOT/'tests/test_handbrake_motion.c'),
        '-Wl,--gc-sections','-lm','-o',str(binary)],check=True)
    reports={}
    for profile in args.profiles:
        reports[profile]={}
        for sign,label in [(1,'right'),(-1,'left')]:
            csv=args.output/(profile+'-'+label+'.csv')
            result=subprocess.run([str(binary),str(args.root),str(args.activation),bindings[profile]['physical_key'],str(csv),str(sign)],capture_output=True,text=True)
            if result.returncode:raise RuntimeError(f'{profile} {label}: {result.stderr}')
            reports[profile][label]=json.loads(result.stdout)
            observed=reports[profile][label]
            if(observed['pull_entry_speed_m_s']<6 or observed['collision_free_pull_frames']<30 or
               not observed['rear_reduction_frames'] or not observed['released_rotating_frames_before_wall']):
                raise ValueError(f'{profile} {label}: insufficient moving/grounded handbrake evidence')
    report={'profiles':reports,'sanitize':args.sanitize,
        'compiled_binary_sha256':hashlib.sha256(binary.read_bytes()).hexdigest(),
        'native_files':{str(p.relative_to(ROOT)):hashlib.sha256(p.read_bytes()).hexdigest() for p in (ROOT/'source_bmw/mw_driving_app.c',ROOT/'include/mw_driving_app.h',ROOT/'source_rockport/rockport_main.c',ROOT/'tests/test_handbrake_motion.c')},'limits':['Identical native paired inputs on original static roads, not original-game trajectory comparison',
        'Same 240-tick prefix, 60-tick handbrake intervention, then countersteer and braking',
        'Walls and terrain remain active; pull deltas exclude wall-contact frames and long recovery can be obstructed',
        'Third replay groups four physics ticks per call; wheel phases and motion must match single-tick replay',
        'Yaw/lateral differences alone are not a drift-fidelity criterion']}
    (args.output/'report.json').write_text(json.dumps(report,indent=2)+'\n');return report

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    for name in ('root','activation','output'):parser.add_argument('--'+name,type=Path,required=True)
    parser.add_argument('--profiles',nargs='+',default=['m3gtre46careerstart']);parser.add_argument('--sanitize',action='store_true')
    args=parser.parse_args();print(json.dumps(verify(args),indent=2))
