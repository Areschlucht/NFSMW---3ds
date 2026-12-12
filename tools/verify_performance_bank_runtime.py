#!/usr/bin/env python3
"""Exercise assembled source bank recipes in the real source driving app/world.

Uses isolated private asset overlays; existing factory assets and player saves
remain untouched. Profile files are an adapter into the existing memory-profile
fixture; native NPB assembly runs before its copied memory admission.
"""
import argparse
import ctypes as C
import json
from pathlib import Path
import subprocess
from build_performance_bank import Bank,Profile,PROFILES,ROOT
from verify_driving_world import source_modules

def verify(a):
    a.output.mkdir(parents=True,exist_ok=True);so=a.output/'bank.so'
    subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-shared','-fPIC','-I'+str(ROOT/'include'),
        str(ROOT/'source_bmw/mw_performance_bank.c'),'-o',str(so)],check=True)
    lib=C.CDLL(str(so));lib.mw_performance_bank_open.argtypes=[C.POINTER(Bank),C.c_void_p,C.c_size_t];lib.mw_performance_bank_open.restype=C.c_bool
    lib.mw_performance_bank_maximum.argtypes=[C.POINTER(Bank),C.c_uint32,C.c_uint32,C.POINTER(C.c_uint32)];lib.mw_performance_bank_maximum.restype=C.c_bool
    lib.mw_performance_bank_assemble.argtypes=[C.POINTER(Bank),C.c_uint32,C.POINTER(C.c_uint32),C.POINTER(Profile)];lib.mw_performance_bank_assemble.restype=C.c_bool
    raw=a.packet.read_bytes();buffer=C.create_string_buffer(raw);bank=Bank();assert lib.mw_performance_bank_open(C.byref(bank),buffer,len(raw))
    binary=a.output/'driving-bank'
    modules=source_modules()+[ROOT/'source_bmw/mw_driving_app.c',ROOT/'source_bmw/mw_story_services.c']
    flags=['-O1','-g','-fsanitize=address,undefined','-fno-omit-frame-pointer'] if a.sanitize else ['-O2']
    subprocess.run(['cc','-std=c11',*flags,'-Wall','-Wextra','-Werror','-fno-fast-math','-ffp-contract=off',
        '-ffunction-sections','-fdata-sections','-I'+str(ROOT/'include'),*[str(p) for p in modules],str(ROOT/'tests/test_driving_app.c'),
        '-Wl,--gc-sections','-lm','-o',str(binary)],check=True)
    bindings=json.loads((a.root/'physics/vehicle-bindings.json').read_text())['profiles'];reports={}
    profiles=PROFILES if not a.profile else tuple(a.profile)
    for name in profiles:
        row=bindings[name];key=int(row['physical_key'],16);maxima=[]
        for kind in range(7):
            value=C.c_uint32();assert lib.mw_performance_bank_maximum(C.byref(bank),key,kind,C.byref(value));maxima.append(value.value)
        for label,recipe in [('first',[int(x>0) for x in maxima]),('maximum',maxima)]:
            output=Profile();levels=(C.c_uint32*7)(*recipe);assert lib.mw_performance_bank_assemble(C.byref(bank),key,levels,C.byref(output))
            overlay=a.output/(name+'-'+label);overlay.mkdir(exist_ok=True);physics=overlay/'physics';physics.mkdir(exist_ok=True)
            for asset in a.root.iterdir():
                if asset.name=='physics':continue
                target=overlay/asset.name
                if not target.exists():target.symlink_to(asset.resolve(),target_is_directory=asset.is_dir())
            emitted={name+'.'+ext:bytes(getattr(output,field)) for field,ext in [('runtime','nvr'),('wheels','ndp'),('mechanical','mmp'),('body','nbs'),('owner','nvp')]}
            for asset in (a.root/'physics').iterdir():
                if asset.name in emitted:continue
                target=physics/asset.name
                if not target.exists():target.symlink_to(asset.resolve(),target_is_directory=asset.is_dir())
            for filename,data in emitted.items():(physics/filename).write_bytes(data)
            result=subprocess.run([str(binary),str(overlay),str(a.root/'world.nwc'),str(a.activation),name,row['collision_file'][:-4],
                row['physical_key'],row['collision_model_key'],'--memory-profile'],capture_output=True,text=True)
            if result.returncode:raise ValueError((name,label,result.stderr,result.stdout))
            report=json.loads(result.stdout)
            if report['ticks']!=1560 or report['maximum_speed_mps']<=1 or report['maximum_displacement_m']<=5:raise ValueError('Assembled profile did not drive meaningfully')
            reports[name+'-'+label]=dict(levels=recipe,**report)
    report=dict(recipes=reports,sanitize=a.sanitize,limits=['Native source bank assembly and actual copied-memory driving-app execution on static original world',
        'Not a full GameCube trajectory comparison, player purchase/save UI acceptance or console performance measurement'])
    (a.output/'report.json').write_text(json.dumps(report,indent=2)+'\n');return report
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for name in ('root','packet','activation','output'):p.add_argument('--'+name,type=Path,required=True)
    p.add_argument('--sanitize',action='store_true');p.add_argument('--profile',action='append')
    a=p.parse_args();print(json.dumps(verify(a),indent=2))
