#!/usr/bin/env python3
"""Exercise staged AI behavior in real source physics sessions/static world."""
import argparse
import json
from pathlib import Path
import subprocess
from verify_driving_world import ROOT,source_modules

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for n in ('root','world','activation','output'):p.add_argument('--'+n,type=Path,required=True)
    a=p.parse_args();a.output.mkdir(parents=True,exist_ok=True);binary=a.output/'ai-session'
    modules=source_modules()+[ROOT/'source_bmw'/(n+'.c')for n in ('mw_original_ai_physics','mw_original_ai_session')]
    subprocess.run(['cc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror','-fno-fast-math','-ffp-contract=off',
        '-fsanitize=address,undefined','-fno-omit-frame-pointer','-ffunction-sections','-fdata-sections',
        '-I'+str(ROOT/'include'),*[str(x)for x in modules],str(ROOT/'tests/test_original_ai_session_world.c'),
        '-Wl,--gc-sections','-lm','-o',str(binary)],check=True)
    r=subprocess.run([str(binary),str(a.root),str(a.world),str(a.activation)],capture_output=True,text=True)
    if r.returncode:raise RuntimeError(r.stderr+r.stdout)
    report=json.loads(r.stdout);(a.output/'report.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
