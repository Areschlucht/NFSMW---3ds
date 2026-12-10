#!/usr/bin/env python3
"""Compile selected, unmodified upstream function bodies against native scalars.

This is a finite-input host comparison, not a whole-vehicle/GameCube equivalence
claim. Supply a separate checkout; no download or application edits occur.
"""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]


def function(text, signature):
    start = text.index(signature)
    opening = text.index('{', start)
    depth = 1
    end = opening + 1
    while depth:
        depth += (text[end] == '{') - (text[end] == '}')
        end += 1
    return text[start:end]


def compare(upstream):
    base = upstream / 'src/Speed/Indep'
    paths = {
        'info': base/'Src/Physics/PhysicsInfo.cpp',
        'engine': base/'Src/Physics/Behaviors/EngineRacer.cpp',
        'util': base/'Src/Sim/Util.h',
        'math': base/'Libs/Support/Utility/UMath.h',
        'conversion': base/'Tools/Inc/ConversionUtil.hpp',
        'types': base/'Src/Sim/SimTypes.h',
    }
    text = {key: path.read_text() for key, path in paths.items()}
    if 'DRIVER_REMOTE = 6,' not in text['types']:
        raise ValueError('Remote driver enum changed: inspect before comparing')
    selected = [
        function(text['info'], 'float Physics::Info::Torque('),
        function(text['engine'], 'float EngineRacer::GetEngineTorque('),
        function(text['engine'], 'float EngineRacer::GetBrakingTorque('),
        function(text['util'], 'inline unsigned int UTIL_InterprolateIndex('),
        function(text['math'], 'inline float Clamp(const float'),
        function(text['math'], 'inline float Lerp(const float'),
        function(text['math'], 'inline unsigned int Min(const unsigned int'),
        function(text['conversion'], 'inline Nm FTLB2NM('),
    ]
    preamble = r'''
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
extern "C" {
#include "mw_physics_engine.h"
#include "mw_physics_transmission.h"
}
using Rpm=float; using FtLbs=float; using Nm=float;
constexpr unsigned DRIVER_REMOTE=6;
// Only finite inputs are admitted by this comparison. These shims implement
// the min/max macros; the actual Clamp/Lerp/Min functions below are upstream.
#define VU0_floatmax(a,b) std::fmax(a,b)
#define VU0_floatmin(a,b) std::fmin(a,b)
namespace Attrib { namespace Gen {
struct engine {
    const float *values; unsigned count; float idle,maximum,redline;
    float IDLE() const { return idle; }
    float MAX_RPM() const { return maximum; }
    float RED_LINE() const { return redline; }
    unsigned Num_TORQUE() const { return count; }
    unsigned Num_ENGINE_BRAKING() const { return count; }
    float TORQUE(unsigned i) const { return values[i]; }
    float ENGINE_BRAKING(unsigned i) const { return values[i]; }
}; }}
namespace Physics { namespace Info { float Torque(const Attrib::Gen::engine&,float); }}
struct Vehicle { unsigned driver; unsigned GetDriverClass() const { return driver; }};
struct EngineRacer {
    Attrib::Gen::engine mEngineInfo; float mInductionBoost,mNOSBoost; Vehicle vehicle;
    const Vehicle *GetVehicle() const { return &vehicle; }
    float GetEngineTorque(Rpm) const;
    float GetBrakingTorque(float,float) const;
};
'''
    helpers = '\nnamespace UMath {\n'+'\n'.join(selected[4:7])+'\n}\n'+selected[3]+'\n'+selected[7]
    driver = r'''
static uint32_t random_state=0x20053d5;
static unsigned random_value(){random_state^=random_state<<13;random_state^=random_state>>17;random_state^=random_state<<5;return random_state;}
static uint32_t bits(float x){uint32_t v;std::memcpy(&v,&x,4);return v;}
static unsigned comparisons=0,different=0,max_ulp=0;
static void check(float a,float b){
    ++comparisons;
    if(!std::isfinite(a)||!std::isfinite(b)){++different;max_ulp=UINT32_MAX;return;}
    // All compared pairs have the same sign except possible signed zero.
    unsigned delta=a==b?0:(bits(a)>bits(b)?bits(a)-bits(b):bits(b)-bits(a));
    different+=delta!=0;if(delta>max_ulp)max_ulp=delta;
}
int main(){
    for(unsigned trial=0;trial<8192;++trial){
        float torque[16],braking[16];unsigned n=2+random_value()%15;
        for(unsigned i=0;i<16;++i){torque[i]=float(random_value()%16001)/16; braking[i]=float(int(random_value()%301)-100)/100;}
        const float rpm_cases[]={-500,0,800,4000,6900,8000,20000};
        float rpm=trial<7?rpm_cases[trial]:float(random_value()%210001)/10-500;
        MwPhysicsEngineCurve c={torque,n,800,8000,6900};
        EngineRacer engine={{torque,n,800,8000,6900},float(random_value()%401)/100,float(random_value()%401)/100,{trial%8}};
        check(Physics::Info::Torque(engine.mEngineInfo,rpm),mw_physics_engine_curve_raw(&c,rpm));
        check(engine.GetEngineTorque(rpm),mw_physics_transmission_output_torque_nm(&c,rpm,engine.mInductionBoost,engine.mNOSBoost,engine.vehicle.driver));
        unsigned bcount=1+trial%16;
        engine.mEngineInfo={braking,bcount,800,8000,6900};
        MwPhysicsEngineCurve b={braking,bcount,800,8000,6900};
        check(engine.GetBrakingTorque(torque[0],rpm),mw_physics_transmission_engine_braking(&b,torque[0],rpm));
    }
    std::printf("{\"comparisons\":%u,\"different\":%u,\"max_ulp\":%u}\n",comparisons,different,max_ulp);
    return different?1:0;
}
'''
    with tempfile.TemporaryDirectory(prefix='nfsmw-upstream-compare-') as tmp:
        tmp = Path(tmp)
        source = tmp/'reference.cpp'
        source.write_text(preamble+helpers+'\n'+'\n'.join(selected[:3])+driver)
        objects = []
        for name in ('mw_physics_engine', 'mw_physics_transmission'):
            obj = tmp/(name+'.o')
            subprocess.run(['cc','-std=c11','-O2','-ffp-contract=off','-I'+str(ROOT/'include'),'-c',str(ROOT/'source_bmw'/(name+'.c')),'-o',str(obj)],check=True)
            objects.append(str(obj))
        subprocess.run(['c++','-std=c++17','-O2','-march=native','-ffp-contract=fast','-Wall','-Wextra','-Werror','-I'+str(ROOT/'include'),str(source),*objects,'-lm','-o',str(tmp/'compare')],check=True)
        result = subprocess.run([str(tmp/'compare')],capture_output=True,text=True)
        report = json.loads(result.stdout)
    report.update(cases_per_function=8192, compiler=subprocess.check_output(['c++','--version'],text=True).splitlines()[0], upstream_commit=subprocess.check_output(['git','rev-parse','HEAD'],cwd=upstream,text=True).strip(),
                  upstream_files={str(p.relative_to(upstream)):hashlib.sha256(p.read_bytes()).hexdigest() for p in paths.values()},
                  scope='Finite synthetic torque / torque boost / engine braking only; not full handling equivalence',
                  upstream_host_flags='-O2 -march=native -ffp-contract=fast',native_host_flags='-O2 -ffp-contract=off; explicit fmaf retained')
    return report, result.returncode


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--upstream',type=Path,required=True)
    parser.add_argument('--report',type=Path)
    args = parser.parse_args()
    report, status = compare(args.upstream.resolve())
    output=json.dumps(report,indent=2)+'\n'
    if args.report:
        args.report.write_text(output)
    print(output,end='')
    raise SystemExit(status)
