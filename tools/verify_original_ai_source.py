#!/usr/bin/env python3
"""Exercise staged AI controls with the actual private vehicle source producer."""
import argparse
import json
from pathlib import Path
import subprocess
from verify_driving_world import ROOT,source_modules

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--root',type=Path,required=True);p.add_argument('--output',type=Path,required=True)
    a=p.parse_args();a.output.mkdir(parents=True,exist_ok=True);binary=a.output/'ai-source'
    modules=source_modules()+[ROOT/'source_bmw/mw_original_ai_physics.c']
    subprocess.run(['cc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror','-fno-fast-math',
        '-ffp-contract=off','-fsanitize=address,undefined','-fno-omit-frame-pointer',
        '-ffunction-sections','-fdata-sections','-I'+str(ROOT/'include'),*[str(x) for x in modules],
        str(ROOT/'tests/test_original_ai_source.c'),'-Wl,--gc-sections','-lm','-o',str(binary)],check=True)
    result=subprocess.run([str(binary),str(a.root)],capture_output=True,text=True,check=True)
    report=json.loads(result.stdout);(a.output/'report.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report))
