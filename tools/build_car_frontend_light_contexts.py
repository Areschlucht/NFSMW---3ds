#!/usr/bin/env python3
"""Capture initial FE world harmonic contexts from complete original calls.

Actual FE rigs all use mode0 in the three active slots. Source spherical/trig,
normalization and color arithmetic execute offline; runtime only admits the
resulting contexts. No source trig tables or code are compiled into the game.
"""
import argparse
import ctypes as C
import hashlib
import json
import math
from pathlib import Path
import random
import struct
import subprocess
import tempfile
import zlib
from build_original_car_lights import capture
from car_harmonic_reference import Context
from map_recovery_contact_reference import OriginalContactReference
from vehicle_dolphin_frsqrte import DolphinFrsqrteReference
from vehicle_ppc_reference import OriginalPpcReference,DOL_SHA256

ROOT=Path(__file__).resolve().parents[1]
RIG_SHA='423e8666c235c48cd51e1465d00cd413d661e26715d44dafaa732d43d62b95aa'

def sha(b):return hashlib.sha256(b).hexdigest()

def select_rigs(dol,constructor):
    from unicorn import UC_HOOK_CODE
    from unicorn import ppc_const as r
    ref=OriginalPpcReference(dol.read_bytes());u=ref.uc;events=[]
    ref.allowed=((0x802cc568,0x802cc604),(0x80134604,0x80134618),(0x800f99ec,0x800f99f0))
    u.mem_write(0x8041b970,struct.pack('>I',ref.INSTANCE))
    def hook(uc,pc,size,unused):
        if pc==0x800f99ec:
            events.append({f'r{n}':uc.reg_read(r.UC_PPC_REG_0+n) for n in range(3,9)})
            uc.reg_write(r.UC_PPC_REG_PC,ref.STOP)
    u.hook_add(UC_HOOK_CODE,hook)
    source_by_address={int(row['source_address'],16):row for row in constructor}
    result=[]
    for flow in (3,5,6):
        for garage in range(7):
            u.mem_write(ref.INSTANCE+0x34,struct.pack('>I',garage));u.mem_write(0x8047ff04,struct.pack('>I',flow))
            u.reg_write(r.UC_PPC_REG_22,ref.ENGINE);events.clear();ref._call(0x802cc568,0)
            if len(events)!=1:raise ValueError('Original rig selector call differs')
            event=events[0]
            if event['r6']!=0 or event['r7']!=0x80467088 or event['r8']!=ref.ENGINE:raise ValueError('Original rig producer argument contract differs')
            row=source_by_address[event['r4']]
            if flow==6 and row['name']!='CarsInGame':raise ValueError('Original flow6 override differs')
            result.append(dict(game_flow=flow,garage_type=garage,rig=row['name'],source_address=row['source_address']))
    return result

def build(args):
    from unicorn import ppc_const as r
    packet=args.rigs.read_bytes()
    if sha(packet)!=RIG_SHA:raise ValueError('Initial source rig packet differs')
    raw=args.dol.read_bytes();_,constructor=capture(args.dol)
    selection=select_rigs(args.dol,constructor)
    chosen={row['garage_type']:row for row in selection if row['game_flow']==3 and row['garage_type'] in range(1,6)}
    constructors={row['name']:row for row in constructor}
    result=[];cases=0;rng=random.Random(0x800f9b60)
    identity=(1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1)
    with DolphinFrsqrteReference(args.dolphin) as estimate:
        ref=OriginalContactReference(raw,estimate)
        ref.extra_allowed=((0x800f99c4,0x800f9ed0),(0x80060ac0,0x80060b8c),(0x8010b704,0x8010b7e8),
            (0x800f9420,0x800f9510),(0x8005ce20,0x8005d338),(0x8005e090,0x8005e234),
            (0x80329fa4,0x8032a008))
        u=ref.u;stack=0x7000f000;context=0x60002000;position=0x60003000;view=0x60004000;matrix=0x60004100
        def call(address,gprs):
            ref.pair1={};u.reg_write(r.UC_PPC_REG_1,stack);u.reg_write(r.UC_PPC_REG_LR,0x6000fff0)
            for n,value in enumerate(gprs):u.reg_write(r.UC_PPC_REG_3+n,value)
            u.emu_start(address,0x6000fff0,count=32768,timeout=2000000)
            if u.reg_read(r.UC_PPC_REG_PC)!=0x6000fff0:raise ValueError('Original FE context call exceeded budget')
        u.mem_write(0x80467088,struct.pack('>16f',*identity))
        for garage in range(1,6):
            rig=constructors[chosen[garage]['rig']];rig_bytes=bytes.fromhex(rig['original_be']);address=int(rig['source_address'],16)
            if any(row['mode']!=0 for row in rig['lights'][1:]):raise ValueError('Initial FE rig is not source mode0')
            u.mem_write(address,rig_bytes);baseline=None
            for case in range(args.cases_per_garage):
                # Synthetic view/position variation is only an input fixture.
                # Every light direction and output value is source-produced.
                angle=rng.uniform(-3.1,3.1);c=math.cos(angle);s=math.sin(angle)
                values=identity if case==0 else (c,s,0,0,-s,c,0,0,0,0,1,0,*[rng.uniform(-100,100)for _ in range(3)],1)
                car=(0,0,0,1) if case==0 else (*[rng.uniform(-1000,1000)for _ in range(3)],1)
                u.mem_write(context,bytes([0xa5])*292);call(0x800f99c4,[context])
                if bytes(u.mem_read(context,292))!=bytes(292):raise ValueError('Original context reset differs')
                u.mem_write(position,struct.pack('>4f',*car));u.mem_write(matrix,struct.pack('>16f',*values));u.mem_write(view,bytes(0x40))
                u.mem_write(view+0x38,struct.pack('>I',matrix))
                call(0x800f99ec,[context,address,position,0,0x80467088,view])
                if u.reg_read(r.UC_PPC_REG_3)!=1:raise ValueError('Original FE rig producer failed')
                data=bytes(u.mem_read(context,292));consumed=data[4:132]+data[196:212]+data[:4]
                if baseline is None:baseline=consumed
                elif consumed!=baseline:raise ValueError('Initial source FE world context unexpectedly depends on position/view')
                cases+=1
            result.append(dict(garage_type=garage,rig=rig['name'],source_address=rig['source_address'],
                context_be=baseline.hex(),active_modes=[row['mode']for row in rig['lights'][1:]]))
    native=bytearray(struct.pack('<4s7I',b'NFL1',1,976,0,5,176,96,0)+bytes.fromhex(DOL_SHA256)+bytes.fromhex(RIG_SHA))
    for row in result:
        values=struct.unpack('>36fI',bytes.fromhex(row['context_be']))
        native+=struct.pack('<4I36fI12x',row['garage_type'],int(row['source_address'],16),0,0,*values)
    if len(native)!=976:raise ValueError('Native FE context bank layout differs')
    struct.pack_into('<I',native,12,zlib.crc32(native[16:]));args.output.mkdir(parents=True,exist_ok=True)
    destination=args.output/'frontend-light-contexts.nfl';destination.write_bytes(native)
    with tempfile.TemporaryDirectory() as td:
        library=Path(td)/'frontend-context.so'
        subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-pedantic','-shared','-fPIC','-I'+str(ROOT/'include'),str(ROOT/'source_bmw/mw_car_frontend_light_context.c'),'-lm','-o',str(library)],check=True)
        class Bank(C.Structure):_fields_=[('data',C.c_void_p),('bytes',C.c_size_t)]
        lib=C.CDLL(str(library));lib.mw_car_frontend_light_contexts_open.argtypes=[C.POINTER(Bank),C.c_void_p,C.c_size_t];lib.mw_car_frontend_light_contexts_open.restype=C.c_bool
        lib.mw_car_frontend_light_context.argtypes=[C.POINTER(Bank),C.c_uint32,C.POINTER(Context)];lib.mw_car_frontend_light_context.restype=C.c_bool
        data=C.create_string_buffer(bytes(native));bank=Bank();assert lib.mw_car_frontend_light_contexts_open(C.byref(bank),data,len(native))
        for row in result:
            out=Context();assert lib.mw_car_frontend_light_context(C.byref(bank),row['garage_type'],C.byref(out))
            expected=bytes.fromhex(row['context_be']);actual=struct.pack('>36fI',*out.colour,*out.direction,*out.eye,out.type)
            if actual!=expected:raise ValueError('Native FE world context differs from complete original call')
    report=dict(schema=1,dol_sha256=DOL_SHA256,rig_packet_sha256=RIG_SHA,native_sha256=sha(native),
        original_selector_cases=len(selection),selection=selection,original_reset_calls=cases,original_setup_calls=cases,
        position_view_invariance=True,native_context_mismatches=0,records=result,
        limits=['Initial source mode0 FE rigs only, not subsequent debug/rig overrides or ingame mode2',
                'View/position variation is a numeric entry fixture; source FE camera lifecycle is not executed',
                'Actual local model/camera cloning and final material/pixel rendering remain separate consumers',
                'Original Gekko arithmetic is evaluated in the existing bounded offline reference model, not captured console pixels'])
    (args.output/'manifest.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps({key:report[key]for key in ('original_selector_cases','original_setup_calls','position_view_invariance','native_context_mismatches','native_sha256')},indent=2))

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    for name in ('dol','rigs','dolphin','output'):parser.add_argument('--'+name,type=Path,required=True)
    parser.add_argument('--cases-per-garage',type=int,default=32)
    args=parser.parse_args()
    if not 1<=args.cases_per_garage<=256:parser.error('cases-per-garage must be1..256')
    build(args)
