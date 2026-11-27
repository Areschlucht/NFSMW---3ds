#!/usr/bin/env python3
"""Bit-compare recovered ordinary placement and sine with unchanged USA PPC."""
import argparse,ctypes,hashlib,json,random,struct,subprocess,tempfile
from pathlib import Path
from camera_recovery_verify import Reference,DOL_SHA,Cache
from camera_recovery_tuning_verify import Tuning
from camera_recovery_direction_verify import DirectionReference
from vehicle_dolphin_frsqrte import DolphinFrsqrteReference

class Placement(ctypes.Structure):
    _fields_=[('eye',ctypes.c_float*3),('look',ctypes.c_float*3)]

class PlacementReference(Reference):
    TUNING=0x81605000;EYE=0x81606000;LOOK=0x81607000
    def sine(self,angle):
        from unicorn import ppc_const as r
        self.uc.reg_write(r.UC_PPC_REG_3,angle);self.uc.reg_write(r.UC_PPC_REG_LR,0x81700100)
        self.allowed=((0x8005ce20,0x8005ceec),);self.run(0x8005ce20,0x81700100)
        return struct.pack('>f',struct.unpack('>d',struct.pack('>Q',self.uc.reg_read(r.UC_PPC_REG_FPR0+1)))[0])
    def fov(self,turns):
        from unicorn import ppc_const as r
        u=self.uc;mover=bytearray(0x124);struct.pack_into('>I',mover,0x84,self.LAYOUT)
        u.mem_write(self.INSTANCE,bytes(mover));u.mem_write(self.LAYOUT,struct.pack('>f',turns));u.reg_write(r.UC_PPC_REG_29,0x803d0000)
        self.allowed=((0x80074b38,0x80074b7c),(0x8005ce20,0x8005ceec),(0x8005cf28,0x8005cf50),(0x8005d1f0,0x8005d338))
        self.extra_write_ranges=((self.STACK+0x1d0,self.STACK+0x1d8),)
        self.run(0x80074b38,0x80074b7c);return u.reg_read(r.UC_PPC_REG_10)
    def placement(self,angle,mode,tuning,accel,lag,lateral,height):
        from unicorn import ppc_const as r
        u=self.uc;mover=bytearray(0x124);struct.pack_into('>2I',mover,0x88,self.EYE,self.LOOK)
        u.mem_write(self.INSTANCE,bytes(mover));u.mem_write(self.EYE,bytes(132));u.mem_write(self.LOOK,bytes(132))
        u.mem_write(self.TUNING,struct.pack('>44f',*tuning.fields));u.mem_write(self.STACK+0x48,struct.pack('>3f',*accel))
        u.mem_write(self.STACK+0x58,struct.pack('>3f',lag,lateral,height))
        u.reg_write(r.UC_PPC_REG_26,int(mode>=2));u.reg_write(r.UC_PPC_REG_29,self.TUNING);u.reg_write(r.UC_PPC_REG_30,angle)
        self.allowed=((0x800739d0,0x80073b7c),(0x8005ce20,0x8005ceec),(0x8005cf28,0x8005cf50),(0x80071ec4,0x80071f2c),(0x80072988,0x80072990),(0x8020836c,0x802083c4))
        self.extra_write_ranges=((self.EYE,self.EYE+132),(self.LOOK,self.LOOK+132))
        self.run(0x800739d0,0x80073b7c)
        return b''.join(bytes(u.mem_read(p+a*44+8,4)) for p in (self.EYE,self.LOOK) for a in range(3))

class SpaceReference(DirectionReference):
    CHANNEL=0x81605000;CONTROLLER=0x81606000
    def space(self,direction,position):
        from unicorn import ppc_const as r
        u=self.uc;matrix=[1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1]
        u.mem_write(self.INSTANCE,struct.pack('>16f',*matrix));mover=bytearray(0x124)
        struct.pack_into('>I',mover,0x80,self.CONTROLLER);struct.pack_into('>I',mover,0x90,self.CHANNEL);u.mem_write(self.LAYOUT,bytes(mover))
        channels=bytearray(132)
        for a in range(3):struct.pack_into('>f',channels,a*44,direction[a])
        u.mem_write(self.CHANNEL,bytes(channels));controller=bytearray(128);struct.pack_into('>3f',controller,0x18,*position);u.mem_write(self.CONTROLLER,bytes(controller))
        u.reg_write(r.UC_PPC_REG_28,self.LAYOUT);u.reg_write(r.UC_PPC_REG_29,self.INSTANCE+16)
        self.allowed=((0x8007325c,0x800732d4),(0x80060ac0,0x80060b8c),(0x80060e14,0x80060e58));self.extra_write_ranges=()
        self.run(0x8007325c,0x800732d4);return bytes(u.mem_read(self.INSTANCE,64))

def verify(dol):
    root=Path(__file__).resolve().parents[1];ref=PlacementReference(dol.read_bytes());rng=random.Random(0x800739d0)
    count=0
    with tempfile.TemporaryDirectory(prefix='camera-placement-') as td:
        so=Path(td)/'placement.so'
        subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-fno-fast-math','-ffp-contract=off','-shared','-fPIC','-I'+str(root/'include'),str(root/'source_bmw/mw_original_camera_placement.c'),str(root/'source_bmw/mw_gekko_math.c'),'-lm','-o',str(so)],check=True)
        lib=ctypes.CDLL(str(so));sin=lib.mw_original_camera_sine;sin.argtypes=[ctypes.c_uint16];sin.restype=ctypes.c_float
        for angle in range(65536):
            actual=struct.pack('>f',sin(angle));expected=ref.sine(angle)
            if actual!=expected:raise AssertionError(('sine',angle,actual.hex(),expected.hex()))
        fov=lib.mw_original_camera_fov;fov.argtypes=[ctypes.c_float,ctypes.c_void_p,ctypes.POINTER(ctypes.c_uint16)];fov.restype=ctypes.c_bool
        table=ctypes.create_string_buffer(struct.pack('<257H',*struct.unpack('>257H',ref.dol.read(0x80415fe4,514))))
        for turns in range(32768):
            actual=ctypes.c_uint16();assert fov(turns,table,ctypes.byref(actual));expected=ref.fov(turns)
            if actual.value!=expected:raise AssertionError(('fov',turns,actual.value,expected))
        fn=lib.mw_original_camera_placement;arr=ctypes.c_float*3
        fn.argtypes=[ctypes.POINTER(Cache),ctypes.c_uint,ctypes.POINTER(Tuning),arr,ctypes.c_float,ctypes.c_float,ctypes.c_float,ctypes.POINTER(Placement)];fn.restype=ctypes.c_bool
        for mode in range(7):
            for index in range(100):
                sample=rng.randrange(2);at=0x80416578+mode*352+sample*176
                t=Tuning((ctypes.c_float*44)(*struct.unpack('>44f',ref.dol.read(at,176))))
                angle=rng.choice([0,65535,1820,63716,60000,40000,8192,rng.randrange(65536)])
                accel=arr(*[rng.uniform(-15,15) for _ in range(3)])
                lag,lateral,height=[ctypes.c_float(v).value for v in (rng.uniform(-10,-1),rng.uniform(-1,1),rng.uniform(.5,4))]
                p=Cache();p.angle=angle;out=Placement()
                assert fn(ctypes.byref(p),mode,ctypes.byref(t),accel,lag,lateral,height,ctypes.byref(out))
                actual=struct.pack('>6f',*out.eye,*out.look);expected=ref.placement(angle,mode,t,accel,lag,lateral,height)
                if actual!=expected:raise AssertionError(('placement',mode,index,struct.unpack('>6f',actual),struct.unpack('>6f',expected)))
                count+=1
        oracle=DolphinFrsqrteReference('/workspace/port-research/driving-engine/references/dolphin');space_ref=SpaceReference(dol.read_bytes(),oracle.estimate)
        space=lib.mw_original_camera_space;space.argtypes=[arr,arr,ctypes.POINTER(ctypes.c_float)];space.restype=ctypes.c_bool
        for i in range(1000):
            direction=arr(*([0,0,0] if i==0 else [rng.uniform(-1,1) for _ in range(3)]));position=arr(*[rng.uniform(-100,100) for _ in range(3)]);matrix=(ctypes.c_float*16)()
            assert space(direction,position,matrix);expected=space_ref.space(direction,position)
            if struct.pack('>16f',*matrix)!=expected:raise AssertionError(('space',i,list(matrix),struct.unpack('>16f',expected)))
        oracle.close()
    return dict(dol_sha256=DOL_SHA,sine_float_bit_cases=65536,fov_reencoding_cases=32768,placement_six_float_bit_cases=count,space_matrix_bit_cases=1000,original_windows=['800739D0..80073B78','80071EC4..80071F28','8005CE20..8005CEEA','8005CF28..8005CF4C','8020836C..802083C0','80074B38..80074B78','8005D1F0..8005D334','80073260..800732D0'],instructions_patched=0,limitations=['Placement targets only, with explicit already filtered local acceleration and post-speed-hug profile inputs','Space normalization suppliesfrsqrtehardwareestimateviaexistingpinnedDolphinoracle','No claim of complete camera output, collision, timers, tilt, noise, or original WorldConn pose producer parity'])
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--dol',type=Path,required=True);p.add_argument('--output',type=Path,required=True);a=p.parse_args();report=verify(a.dol);a.output.write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
