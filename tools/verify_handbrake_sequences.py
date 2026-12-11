#!/usr/bin/env python3
"""Compare sustained steering/handbrake routing with bounded original calls.

Actual stock steering attributes; explicit synthetic speed/slip/contact inputs.
This verifies control arithmetic and routing, not whole-car drift trajectories.
"""
import argparse
import ctypes as C
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import tempfile
from vehicle_player_input_reference import PlayerReference,SteeringState,SteeringInput,RouteState,RouteInput,RouteResult,GroundWheel,f32,bits
from vehicle_attributes import VehicleAttributes
from vehicle_export_contact import component_reference
from vehicle_verify_original import ATTR_SHA
from vehicle_ppc_reference import DOL_SHA256

ROOT=Path(__file__).resolve().parents[1]
def adjacent(value,offset):
    raw=struct.unpack('>I',bits(value))[0]
    return struct.unpack('>f',struct.pack('>I',raw+offset))[0]

def verify(dol,attributes):
    raw=attributes.read_bytes()
    if hashlib.sha256(raw).hexdigest()!=ATTR_SHA:raise ValueError('Unexpected attributes revision')
    db=VehicleAttributes(raw);reference=PlayerReference(dol.read_bytes());profiles=[];counts={'steering':0,'routing':0}
    witnesses={'rear_handbrake':0,'front_handbrake':0,'hard_turn_multiplier':0,'history_floor':0,'history_recovered':0}
    for name in ('m3gtre46careerstart','bmwm3gtre46','cobaltss','gti','is300','punto'):
        car=db.find('pvehicle',name);tires,_=component_reference(db,car,'tires',0)
        profiles.append({'name':name,'physical_key':f'{car["key"]:08x}','steering':db.field_value(tires,'STEERING')['value']})
    with tempfile.TemporaryDirectory(prefix='nfsmw-handbrake-') as tmp:
        so=Path(tmp)/'input.so'
        subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-ffp-contract=off','-fno-fast-math',
            '-shared','-fPIC','-I'+str(ROOT/'include'),str(ROOT/'source_bmw/mw_original_player_input.c'),
            str(ROOT/'source_bmw/mw_physics_grip.c'),'-lm','-o',str(so)],check=True)
        dll=C.CDLL(str(so));init=dll.mw_player_steering_init;init.argtypes=[C.POINTER(SteeringState)];init.restype=C.c_bool
        steer=dll.mw_player_steering_step;steer.argtypes=[C.POINTER(SteeringState),C.POINTER(SteeringInput),C.POINTER(C.c_float)];steer.restype=C.c_bool
        route=dll.mw_player_route_wheels;route.argtypes=[C.POINTER(RouteState),C.POINTER(RouteInput),C.POINTER(GroundWheel),C.POINTER(RouteResult)];route.restype=C.c_bool
        for profile in profiles:
            for initial_clock in (0,100):
                steering=SteeringState();assert init(C.byref(steering));routing=RouteState(1);clock=f32(initial_clock)
                for frame in range(240):
                    dt=f32((1/120,1/60,1/30)[frame%3]);clock=f32(clock+dt)
                    phase=frame%120
                    hand=f32(0 if phase<20 or phase>=80 else 1)
                    if phase in (20,21,79):hand=(adjacent(.5,-1),f32(.5),adjacent(.2,1))[(20,21,79).index(phase)]
                    mph=f32((2.236989974975586))
                    speed=(f32(-5),adjacent(f32(10/mph),-1),f32(10/mph),adjacent(f32(80/mph),-1),f32(80/mph),40)[frame%6]
                    command=f32((0,1,-1,.5,-.5,0)[(frame//20)%6])
                    brake=f32((0,.5,adjacent(.5,1),1)[frame%4]);throttle=f32((0,.8,adjacent(.8,1),1)[frame%4])
                    si=SteeringInput(raw_steering=command,forward_speed=speed,throttle=throttle,brake=brake,
                        handbrake=hand,seconds=dt,time=clock,tire_steering=profile['steering'],
                        rear_slip_angle_turns=(C.c_float*2)(-.04,.04),interface_mode=0)
                    expected_state,expected_turns=reference.steering(steering,si);turns=C.c_float()
                    assert steer(C.byref(steering),C.byref(si),C.byref(turns))
                    if bytes(steering)!=bytes(expected_state) or bits(turns.value)!=bits(expected_turns):
                        raise AssertionError(('steering',profile['name'],initial_clock,frame,turns.value,expected_turns))
                    counts['steering']+=1
                    ri=RouteInput(forward_speed=speed,slip_angle_9c=f32((-.08,0,.08)[frame%3]),handbrake=hand,
                        brake=brake,throttle=throttle,seconds=dt,steering=command,body_24=.1,source_speed_bc=abs(speed),
                        grip_d0=1,grip_d4=1,source_e4_70=f32((0,.5,1)[frame%3]),yaw_control=.35,
                        controller_present=True,settings_present=True,controller_byte_2a=True,
                        effect_present=frame%2==0,effect_4=.25,effect_8=-.5,wheel_disable_mask=0)
                    wheels=(GroundWheel*4)()
                    for j,wheel in enumerate(wheels):
                        wheel.tire.grip_factor=wheel.tire.lateral_grip_factor=1
                        wheel.tire.lateral_scale=wheel.tire.longitudinal_scale=1
                        wheel.tire.longitudinal_slip=f32(j*.2)
                    expected_route,expected_wheels,expected_peak=reference.routing(routing,ri,wheels)
                    peak=RouteResult();assert route(C.byref(routing),C.byref(ri),wheels,C.byref(peak))
                    if bytes(routing)!=bytes(expected_route) or bytes(wheels)!=bytes(expected_wheels) or bytes(peak)!=bytes(expected_peak):
                        raise AssertionError(('routing',profile['name'],initial_clock,frame))
                    for j,wheel in enumerate(wheels):
                        if wheel.tire.brake.handbrake_input:
                            witnesses['rear_handbrake' if j>=2 else 'front_handbrake']+=1
                        if wheel.tire.brake.handbrake_input>1:witnesses['hard_turn_multiplier']+=1
                    witnesses['history_floor']+=routing.history==.5
                    witnesses['history_recovered']+=routing.history==1 and phase>=80
                    counts['routing']+=1
    assert witnesses['rear_handbrake'] and not witnesses['front_handbrake']
    assert witnesses['hard_turn_multiplier'] and witnesses['history_floor'] and witnesses['history_recovered']
    sources=[ROOT/'source_bmw/mw_original_player_input.c',ROOT/'source_bmw/mw_physics_grip.c']
    return dict(dol_sha256=DOL_SHA256,attributes_sha256=ATTR_SHA,profiles=[{k:v for k,v in p.items() if k!='steering'} for p in profiles],
        steps=counts,witnesses=witnesses,float_bit_differences=0,
        native_files={str(p.relative_to(ROOT)):hashlib.sha256(p.read_bytes()).hexdigest() for p in sources},
        limits=['Original steering and wheel-routing prefix only; not complete TuneWheelParams or full vehicle motion',
                'Synthetic speed/slip/yaw-limit/controller/tuning inputs; actual stock STEERING attribute',
                'Reference uses existing bounded Gekko runner; excludes FPSCR/subnormal claims'])

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    for name in ('dol','attributes','report'):parser.add_argument('--'+name,type=Path,required=True)
    args=parser.parse_args();report=verify(args.dol,args.attributes);output=json.dumps(report,indent=2)+'\n'
    args.report.write_text(output);print(output,end='')
