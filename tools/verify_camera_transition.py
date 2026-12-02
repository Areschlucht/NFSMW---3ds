#!/usr/bin/env python3
"""Unchanged EyeCubicInit/LookCubicInit comparison; caller supplies private DOL."""
import argparse
import ctypes as C
import json
import random
import struct
import subprocess
import tempfile
from pathlib import Path
from camera_recovery_cubic_verify import Cubic, packed
from map_recovery_contact_reference import OriginalContactReference
from vehicle_dolphin_frsqrte import DolphinFrsqrteReference
from drive_camera_reference import Camera

ROOT=Path(__file__).resolve().parents[1]
class Reference(OriginalContactReference):
    def __init__(self,*args):
        super().__init__(*args)
        self.extra_allowed+=((0x80067d1c,0x80068010),(0x80060d50,0x80060d88),
                             (0x802082bc,0x8020836c),(0x8005e050,0x8005e090),
                             (0x8010ab58,0x8010ac40),(0x800725e4,0x80072878),
                             (0x80041b14,0x80041b34),(0x80060ac0,0x80060b8c))
    def initialize(self,channels,position,velocity,matrix,anchor,look):
        u=self.u;r=self.reg;self.instructions=0;self.pair1={}
        mover=bytearray(32);struct.pack_into('>I',mover,28,0x60001000)
        camera=bytearray(0x220)
        struct.pack_into('>3f',camera,0x60 if look else 0x40,*position)
        struct.pack_into('>3f',camera,0x208 if look else 0x1e8,*velocity)
        u.mem_write(0x60000000,bytes(mover));u.mem_write(0x60001000,bytes(camera))
        u.mem_write(0x60002000,b''.join(packed(c)for c in channels))
        if matrix is not None:u.mem_write(0x60003000,struct.pack('>16f',*matrix))
        if anchor is not None:u.mem_write(0x60004000,struct.pack('>3f',*anchor))
        for n,v in [(1,0x7000ff00),(3,0x60000000),(4,0x60002000),
                    (5,0x60003000 if matrix is not None else 0),
                    (6,0x60004000 if anchor is not None else 0)]:
            u.reg_write(r.UC_PPC_REG_0+n,v)
        u.reg_write(r.UC_PPC_REG_LR,0x6000fff0)
        u.emu_start(0x80067eec if look else 0x80067dc8,0x6000fff0,count=50000,timeout=1000000)
        if u.reg_read(r.UC_PPC_REG_PC)!=0x6000fff0:raise ValueError('Original initialization budget')
        return bytes(u.mem_read(0x60002000,132))
    def fov(self,channel,prior,velocity):
        u=self.u;r=self.reg;self.instructions=0;self.pair1={}
        mover=bytearray(32);struct.pack_into('>I',mover,28,0x60001000)
        camera=bytearray(0x270);struct.pack_into('>H',camera,0xc4,prior);struct.pack_into('>H',camera,0x26c,velocity)
        u.mem_write(0x60000000,bytes(mover));u.mem_write(0x60001000,bytes(camera));u.mem_write(0x60002000,packed(channel))
        for n,v in [(1,0x7000ff00),(3,0x60000000),(4,0x60002000)]:u.reg_write(r.UC_PPC_REG_0+n,v)
        u.reg_write(r.UC_PPC_REG_LR,0x6000fff0);u.emu_start(0x80067d1c,0x6000fff0,count=50000)
        if u.reg_read(r.UC_PPC_REG_PC)!=0x6000fff0:raise ValueError('FOV initialization budget')
        return bytes(u.mem_read(0x60002000,44))
    def finish(self,camera,previous):
        u=self.u;r=self.reg;self.instructions=0;self.pair1={};sp=0x7000f000
        mover=bytearray(232)
        for offset,address in [(0x84,0x60005000),(0x88,0x60006000),(0x8c,0x60007000),(0x94,0x60008000)]:struct.pack_into('>I',mover,offset,address)
        struct.pack_into('>f',mover,0xc0,camera.ignore);u.mem_write(0x60000000,bytes(mover))
        u.mem_write(0x60005000,packed(camera.fov))
        for name,address in [('eye',0x60006000),('look',0x60007000),('up',0x60008000)]:u.mem_write(address,b''.join(packed(c)for c in getattr(camera,name)))
        for offset,values in [(0x138,[c.value for c in camera.eye]),(0x148,[c.target for c in camera.eye]),(0x158,[c.value for c in camera.look]),(0x168,[c.target for c in camera.look])]:u.mem_write(sp+offset,struct.pack('>3f',*values))
        for n,v in [(1,sp),(31,0x60000000),(19,sp+0x188),(18,sp+0x198)]:u.reg_write(r.UC_PPC_REG_0+n,v)
        u.reg_write(r.UC_PPC_REG_CR,(4 if previous else 2)<<12)
        u.emu_start(0x800725e4,0x80072878,count=50000)
        if u.reg_read(r.UC_PPC_REG_PC)!=0x80072878:raise ValueError('Gate budget')
        return b''.join(bytes(u.mem_read(address,size))for address,size in [(0x60005000,44),(0x60006000,132),(0x60007000,132),(0x60008000,132)])+bytes(u.mem_read(0x600000c0,4))

def verify(a):
    rng=random.Random(0x67dc8);errors=[];count=0
    with tempfile.TemporaryDirectory() as td,DolphinFrsqrteReference(a.dolphin) as estimate:
        so=Path(td)/'transition.so'
        subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-ffp-contract=off',
                        '-shared','-fPIC','-I'+str(ROOT/'include'),str(ROOT/'source_bmw/mw_camera_transition.c'),str(ROOT/'source_bmw/mw_gekko_math.c'),
                        '-lm','-o',str(so)],check=True)
        lib=C.CDLL(str(so));fn=lib.mw_camera_transition_channels
        fn.argtypes=[C.POINTER(Cubic)]+[C.POINTER(C.c_float)]*4;fn.restype=C.c_bool
        fov_fn=lib.mw_camera_transition_fov;fov_fn.argtypes=[C.POINTER(Cubic),C.c_uint16,C.c_uint16];fov_fn.restype=C.c_bool
        gate_fn=lib.mw_camera_transition_finish;gate_fn.argtypes=[C.POINTER(Camera),C.c_bool,C.POINTER(C.c_bool)];gate_fn.restype=C.c_bool
        ref=Reference(a.dol.read_bytes(),estimate)
        for case in range(a.cases):
            channels=(Cubic*3)()
            for c in channels:
                values=[rng.uniform(-20,20)for _ in range(10)]
                c.value,c.derivative,c.target,c.target_derivative=values[:4]
                c.cubic[:]=values[4:8];c.progress=values[8];c.duration=values[9]
                c.state=case%3;c.mode=case%2
            position=(C.c_float*3)(*[rng.uniform(-5000,5000)for _ in range(3)])
            velocity=(C.c_float*3)(*[rng.uniform(-100,100)for _ in range(3)])
            matrix=(C.c_float*16)(*[rng.uniform(-2,2)for _ in range(16)])if case%4<2 else None
            anchor=(C.c_float*3)(*[rng.uniform(-100,100)for _ in range(3)])if case%2 else None
            if case%11==0:channels[0].duration=0
            if case%13==0:
                for i,c in enumerate(channels):c.target=position[i];c.target_derivative=0
                velocity[:]=[0,0,0]
            for look in (False,True):
                native=(Cubic*3).from_buffer_copy(bytes(channels))
                expected=ref.initialize(channels,position,velocity,matrix,anchor,look)
                success=fn(native,position,velocity,matrix,anchor)
                actual=b''.join(packed(c)for c in native);count+=1
                if not success or actual!=expected:
                    errors.append(dict(case=case,look=look,words=[i//4 for i in range(0,132,4)if actual[i:i+4]!=expected[i:i+4]]))
            prior,rate=rng.randrange(65536),rng.randrange(65536);fov=Cubic.from_buffer_copy(bytes(channels[0]));expected=ref.fov(fov,prior,rate)
            if not fov_fn(C.byref(fov),prior,rate)or packed(fov)!=expected:errors.append(dict(case=case,stage='fov'))
            camera=Camera()
            for name in ('eye','look','up'):
                for i in range(3):getattr(camera,name)[i]=channels[i]
            camera.fov=channels[0];camera.ignore=0
            # Cover exact and adjacent50m boundary, no prior camera, aligned,
            # opposed and zero-length views, and unrelated channel state.
            for i in range(3):
                camera.eye[i].value=0;camera.eye[i].target=0
                camera.look[i].value=0;camera.look[i].target=0
            distance=(0,49.999,50,50.001,100)[case%5];camera.eye[0].target=distance
            camera.look[0].value=1;camera.look[0].target=distance+(1 if case%7<5 else -1)
            if case%11==0:camera.look[0].value=0;camera.look[0].target=distance
            if case%4==0:
                for i in range(3):
                    camera.eye[i].value=rng.uniform(-5000,5000)
                    camera.eye[i].target=camera.eye[i].value+rng.uniform(-35,35)
                    camera.look[i].value=camera.eye[i].value+rng.uniform(-2,2)
                    camera.look[i].target=camera.eye[i].target+rng.uniform(-2,2)
            elif case%4==1:
                # Adjacent source float facing boundaries after normalization.
                camera.look[0].target=distance+(-.8999999,-.9,-.9000001)[case%3]
                camera.look[1].target=(1-.9*.9)**.5
            previous=bool(case%3);expected=ref.finish(camera,previous);continuity=C.c_bool()
            if not gate_fn(C.byref(camera),previous,C.byref(continuity)):errors.append(dict(case=case,stage='gate rejected'));continue
            actual=packed(camera.fov)+b''.join(packed(c)for name in ('eye','look','up')for c in getattr(camera,name))+struct.pack('>f',camera.ignore)
            if actual!=expected:errors.append(dict(case=case,stage='gate',words=[i//4 for i in range(0,len(actual),4)if actual[i:i+4]!=expected[i:i+4]]))
        return dict(vector_initializers=count,whole_cubic_states=count*3,fov_initializers=a.cases,gate_cases=a.cases,mismatches=len(errors),first=errors[:5],
                    scope='Unchanged EyeCubicInit80067DC8, LookCubicInit80067EEC, FovCubicInit80067D1C and constructor continuity/snap gate800725E4..80072878; camera selection/provider ownership excluded')

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for name in ('dol','dolphin','output'):p.add_argument('--'+name,type=Path,required=True)
    p.add_argument('--cases',type=int,default=1024);a=p.parse_args()
    report=verify(a);a.output.write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
    if report['mismatches']:raise SystemExit(1)
