#!/usr/bin/env python3
"""Compare recovered gear/clutch state across repeated authorized requests.

No upstream downloads, application edits, or game assets. This checks selected
transitions, not automatic-shift policy or complete vehicle trajectories.
"""
import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess
import tempfile
from compare_upstream_drivetrain import function

ROOT=Path(__file__).resolve().parents[1]


def compare(upstream, gamecube_conversion=False, sanitize=False):
    base=upstream/'src/Speed/Indep'
    paths=[base/'Src/Physics/Behaviors/EngineRacer.cpp',base/'Src/Physics/PhysicsTypes.h',
           base/'Libs/Support/Utility/UMath.h',base/'Tools/Inc/ConversionUtil.hpp']
    engine,types,math,conversion=[p.read_text() for p in paths]
    clutch=function(engine,'struct Clutch {')+';'
    # Field visibility is the sole change to the extracted class. Its method
    # bodies remain untouched; fixtures observe timers as well as output.
    clutch=clutch.replace('private:', 'public:')
    helpers='\n'.join(function(math,s) for s in (
        'inline float Clamp(const float','inline float Ramp(const float'))
    epsilon=re.search(r'const float Epsilon\s*=.*?;',math).group()
    constants='\n'.join(re.search(r'(?:static )?const float '+name+r'\s*=.*?;',engine).group()
        for name in ('Tweak_ClutchEngageTime','Tweak_1stGearClutchEngageTime','Tweak_IdleClutchRPM'))
    policy_start=engine.index('    if (this->mGear == G_REVERSE || this->mGear == G_FIRST) {',engine.index('void EngineRacer::OnTaskSimulate('))
    policy=engine[policy_start:engine.index('    float engine_torque =',policy_start)]
    enums='\n'.join(function(types,'enum '+name+' {')+';' for name in ('GearID','ShiftStatus'))
    getters='\n'.join(function(engine,s) for s in (
        'unsigned int GetNumGearRatios() const','float GetGearRatio(unsigned int idx) const',
        'float GetShiftDelay(unsigned int gear) const'))
    conversion_helper=function(conversion,'inline float RPM2RPS(')
    if gamecube_conversion:
        conversion_helper='inline float RPM2RPS(const Rpm value){return value*0.10471976548433304f;}'
    source=r'''
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
extern "C" {
#include "mw_physics_transmission.h"
}
using Rpm=float; using Seconds=float;
#define VU0_floatmax(a,b) std::fmax(a,b)
#define VU0_floatmin(a,b) std::fmin(a,b)
'''+enums+'\nnamespace UMath {\n'+epsilon+'\n'+helpers+'\n}\n'+clutch+'\n'+constants+'\n'+conversion_helper+r'''
struct Transmission {
    float ratios[10],shift_speed;
    unsigned Num_GEAR_RATIO() const { return 10; }
    float GEAR_RATIO(unsigned index) const { return ratios[index]; }
    float SHIFT_SPEED() const { return shift_speed; }
};
struct EngineRacer {
    Transmission mTranyInfo;
    unsigned mGear=G_FIRST;
    float mGearShiftTimer=0,mAngularVelocity=0,mTransmissionVelocity=0,mThrottle=0;
    Clutch mClutch;
'''+getters+r'''
    ShiftStatus OnGearChange(GearID gear);
    float clutch_stage(float dT,float idle){
        float min_w=RPM2RPS(idle);
        // The real engine samples Update before the later engagement policy.
        float coupling=mClutch.Update(dT);
'''+policy+r'''
        return coupling;
    }
};
'''+function(engine,'ShiftStatus EngineRacer::OnGearChange(')+'\n'+(ROOT/'tools/upstream_shift_state_fixture.cpp').read_text()
    with tempfile.TemporaryDirectory(prefix='nfsmw-upstream-shifts-') as tmp:
        tmp=Path(tmp);cpp=tmp/'reference.cpp';cpp.write_text(source);objects=[]
        checked_flags=['-fsanitize=address,undefined','-fno-omit-frame-pointer','-no-pie'] if sanitize else []
        for name in ('mw_physics_engine','mw_physics_transmission'):
            obj=tmp/(name+'.o');objects.append(str(obj))
            subprocess.run(['cc','-std=c11','-O2',*checked_flags,'-ffp-contract=off','-I'+str(ROOT/'include'),'-c',str(ROOT/'source_bmw'/(name+'.c')),'-o',str(obj)],check=True)
        subprocess.run(['c++','-std=c++17','-O2',*checked_flags,'-ffp-contract=off','-Wall','-Wextra','-Werror','-Wno-sign-compare',
            '-I'+str(ROOT/'include'),str(cpp),*objects,'-lm','-o',str(tmp/'compare')],check=True)
        result=subprocess.run([str(tmp/'compare')],capture_output=True,text=True,check=True)
        report=json.loads(result.stdout)
        report["first_difference_context"]=result.stderr.strip()
    native_paths=[ROOT/'source_bmw/mw_physics_transmission.c',ROOT/'source_bmw/mw_physics_engine.c',ROOT/'include/mw_physics_transmission.h',ROOT/'include/mw_physics_engine.h']
    report.update(native_files={str(p.relative_to(ROOT)):hashlib.sha256(p.read_bytes()).hexdigest() for p in native_paths},
        fixture_sha256=hashlib.sha256((ROOT/'tools/upstream_shift_state_fixture.cpp').read_bytes()).hexdigest(),upstream_commit=subprocess.check_output(['git','rev-parse','HEAD'],cwd=upstream,text=True).strip(),
        upstream_files={str(p.relative_to(upstream)):hashlib.sha256(p.read_bytes()).hexdigest() for p in paths},
        scope='Authorized gear commit and clutch timer/coupling/engagement only; not full shift policy or handling',
        upstream_field_access='Clutch private fields exposed for observation only; arithmetic bodies unchanged',
        conversion_mode='GameCube literal803FBB0C multiplication' if gamecube_conversion else 'Unmodified upstream RPM2RPS division',
        sanitize=sanitize,host_flags='-O2 -ffp-contract=off',compiler=subprocess.check_output(['c++','--version'],text=True).splitlines()[0])
    return report


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--upstream',type=Path,required=True)
    parser.add_argument('--report',type=Path)
    parser.add_argument('--sanitize',action='store_true')
    parser.add_argument('--gamecube-conversion',action='store_true',help='Use the original literal reciprocal multiply instead of upstream RPM division; report this adaptation explicitly')
    args=parser.parse_args();report=compare(args.upstream.resolve(),args.gamecube_conversion,args.sanitize);output=json.dumps(report,indent=2)+'\n'
    if args.report:args.report.write_text(output)
    print(output,end='')
    raise SystemExit(bool(report['differences']))
