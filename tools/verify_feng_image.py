#!/usr/bin/env python3
"""Verify original dynamic image handle/dirty flags, pixel UVs and zero lookup.

Original executable stays private. Pixel UV calls use explicit caller-owned
texture metadata; zero-handle fallback runs the original lookup code itself.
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

from build_frontend_scene import HASHES
from map_recovery_contact_reference import OriginalContactReference
from verify_feng_transform import Data,be
from unicorn import ppc_const as R


class Reference(OriginalContactReference):
    def __init__(self,raw):
        super().__init__(raw,None)
        self.extra_allowed=((0x80132340,0x80132390),(0x80131dd4,0x80131f40),
                            (0x800fd4a0,0x800fd624),(0x80131060,0x80131378),
                            (0x80131600,0x801318e8),(0x801893ec,0x80189978),
                            (0x801899c4,0x80189b18),(0x8018fdf0,0x8018fe18),
                            (0x8018fec8,0x8018ffb0),(0x8013edf4,0x8013ee14),
                            (0x80188b78,0x80188bcc),(0x80189ba8,0x80189c7c))
        self.direct_lookup=False;self.break_calls=0
        self.u.reg_write(R.UC_PPC_REG_2,0x80516dc0)
        self.u.reg_write(R.UC_PPC_REG_13,0x80506dc0)

    def _hook(self,u,address,size,unused):
        if address==0x800fd4a0 and not self.direct_lookup:
            u.reg_write(R.UC_PPC_REG_3,0x60007500)
        elif address==0x8005c358:
            self.break_calls+=1
        else:return super()._hook(u,address,size,unused)
        u.reg_write(R.UC_PPC_REG_PC,u.reg_read(R.UC_PPC_REG_LR))

    def call(self,address):
        self.u.reg_write(R.UC_PPC_REG_1,0x7000f000)
        self.u.reg_write(R.UC_PPC_REG_LR,0x6000fff0)
        self.u.emu_start(address,0x6000fff0,count=10000)
        if self.u.reg_read(R.UC_PPC_REG_PC)!=0x6000fff0:
            raise ValueError('Original image helper instruction budget')


def verify(args):
    raw=args.dol.read_bytes()
    if hashlib.sha256(raw).hexdigest()!=HASHES['dol']:raise ValueError('Wrong original executable')
    ref=Reference(raw);u=ref.u;rng=random.Random(0x80132340)
    root=Path(__file__).resolve().parents[1]
    with tempfile.TemporaryDirectory(prefix='mw-feng-image-') as name:
        library=Path(name)/'image.so'
        subprocess.run(['cc','-shared','-fPIC','-O2','-fno-fast-math','-ffp-contract=off',
                        '-Wall','-Wextra','-Werror','-I'+str(root/'include'),
                        str(root/'source_bmw/mw_feng_image.c'),'-lm','-o',str(library)],check=True)
        lib=C.CDLL(str(library));pair=C.c_float*2
        lib.mw_feng_image_texture_flags.argtypes=[C.c_uint32,C.c_uint32,C.c_uint32]
        lib.mw_feng_image_texture_flags.restype=C.c_uint32
        lib.mw_feng_image_get_bottom_right.argtypes=[C.POINTER(C.c_float),C.c_uint32,C.c_uint32,C.POINTER(C.c_float)]
        lib.mw_feng_image_get_bottom_right.restype=C.c_bool
        lib.mw_feng_image_set_bottom_right.argtypes=[C.c_float,C.c_float,C.c_uint32,C.c_uint32,C.c_uint32,C.POINTER(C.c_float),C.POINTER(C.c_uint32)]
        lib.mw_feng_image_set_bottom_right.restype=C.c_bool
        lib.mw_feng_image_get_center.argtypes=[C.POINTER(Data),C.POINTER(C.c_float)]
        lib.mw_feng_image_get_center.restype=C.c_bool
        for label in ('set_center','set_top_left_y'):
            func=getattr(lib,'mw_feng_image_'+label)
            func.argtypes=[C.POINTER(Data)]+[C.c_float]*(2 if label=='set_center' else 1);func.restype=C.c_bool
        setters=0;uv_sets=0;uv_gets=0;center_gets=0;center_sets=0;top_left_sets=0
        for i in range(args.cases):
            flags=rng.randrange(1<<32);old=rng.choice((0,rng.randrange(1<<32)))
            new=rng.choice((old,0,rng.randrange(1<<32)))
            obj=bytearray(rng.randbytes(96));struct.pack_into('>I',obj,0x1c,flags)
            struct.pack_into('>I',obj,0x24,old);struct.pack_into('>I',obj,0x2c,0x60000100)
            data=rng.randbytes(84)
            for entry in (0x80132340,0x80132368):
                u.mem_write(0x60000000,bytes(obj));u.mem_write(0x60000100,data)
                u.reg_write(R.UC_PPC_REG_3,0x60000000);u.reg_write(R.UC_PPC_REG_4,new);ref.call(entry)
                expected=bytes(u.mem_read(0x60000000,96));actual=bytearray(obj)
                struct.pack_into('>I',actual,0x1c,lib.mw_feng_image_texture_flags(flags,old,new))
                struct.pack_into('>I',actual,0x24,new)
                if expected!=bytes(actual) or bytes(u.mem_read(0x60000100,84))!=data:
                    raise AssertionError(('texture changed non-handle state',i,hex(entry),old,new))
                setters+=1
            width=rng.choice((1,2,3,7,8,32,63,64,127,256,320,640,1024,32767))
            height=rng.choice((1,3,8,32,64,240,480,512,1024,32767))
            px=pair(rng.uniform(-width*2,width*2),rng.uniform(-height*2,height*2))
            texture=bytearray(128);struct.pack_into('>hh',texture,0x44,width,height)
            u.mem_write(0x60007500,bytes(texture));u.mem_write(0x60000000,bytes(obj));u.mem_write(0x60000100,data)
            u.reg_write(R.UC_PPC_REG_3,0x60000000);ref.putfloating(1,px[0]);ref.putfloating(2,px[1]);ref.call(0x80131e80)
            expected_data=bytes(u.mem_read(0x60000100,84));expected_flags=struct.unpack('>I',bytes(u.mem_read(0x6000001c,4)))[0]
            normalized=pair();out_flags=C.c_uint32()
            assert lib.mw_feng_image_set_bottom_right(px[0],px[1],width,height,flags,normalized,C.byref(out_flags))
            actual_data=bytearray(data);struct.pack_into('>2f',actual_data,76,*normalized)
            if expected_data!=bytes(actual_data) or out_flags.value!=expected_flags:
                raise AssertionError(('pixel UV setter',i,width,height,list(px),list(normalized)))
            uv_sets+=1
            u.reg_write(R.UC_PPC_REG_3,0x60000000);u.reg_write(R.UC_PPC_REG_4,0x60000300);u.reg_write(R.UC_PPC_REG_5,0x60000304)
            ref.call(0x80131dd4);expected=bytes(u.mem_read(0x60000300,8));pixels=pair()
            assert lib.mw_feng_image_get_bottom_right(normalized,width,height,pixels)
            if struct.pack('>2f',*pixels)!=expected:raise AssertionError(('pixel UV getter',i))
            uv_gets+=1
            if i<512:
                pose=Data();pose.color[:]=[255]*4
                pose.pivot[:]=[rng.uniform(-100,100) for _ in range(3)]
                pose.position[:]=[rng.uniform(-500,500) for _ in range(3)]
                pose.rotation[:]=[rng.uniform(-1,1) for _ in range(4)]
                pose.size[:]=[rng.uniform(-500,500) for _ in range(3)]
                clean_obj=bytearray(96);struct.pack_into('>II',clean_obj,0x18,1,flags)
                struct.pack_into('>I',clean_obj,0x2c,0x60000100)
                u.mem_write(0x60000000,bytes(clean_obj));u.mem_write(0x60000100,be(pose))
                for kind in (1,5):
                    u.mem_write(0x60000018,struct.pack('>I',kind))
                    for reg,value in ((3,0x60000000),(4,0x60000300),(5,0x60000304)):
                        u.reg_write(R.UC_PPC_REG_0+reg,value)
                    ref.call(0x80131600);expected=bytes(u.mem_read(0x60000300,8));center=pair()
                    assert lib.mw_feng_image_get_center(C.byref(pose),center)
                    assert struct.pack('>2f',*center)==expected;center_gets+=1
                u.mem_write(0x60000018,struct.pack('>I',1))
                desired=pair(rng.uniform(-500,500),rng.uniform(-500,500))
                u.reg_write(R.UC_PPC_REG_3,0x60000000);ref.putfloating(1,desired[0]);ref.putfloating(2,desired[1]);ref.call(0x80131790)
                expected=bytes(u.mem_read(0x60000100,68));actual=Data.from_buffer_copy(pose)
                assert lib.mw_feng_image_set_center(C.byref(actual),*desired)
                assert be(actual)==expected;center_sets+=1
                u.mem_write(0x60000000,bytes(clean_obj));u.mem_write(0x60000100,be(pose))
                for reg,value in ((3,0x60000000),(4,0x60000300),(5,0x60000304)):
                    u.reg_write(R.UC_PPC_REG_0+reg,value)
                ref.call(0x80131060);left=struct.unpack('>f',bytes(u.mem_read(0x60000300,4)))[0]
                u.reg_write(R.UC_PPC_REG_3,0x60000000);ref.putfloating(1,left);ref.putfloating(2,desired[1]);ref.call(0x80131204)
                expected=bytes(u.mem_read(0x60000100,68));actual=Data.from_buffer_copy(pose)
                assert lib.mw_feng_image_set_top_left_y(C.byref(actual),desired[1])
                assert be(actual)==expected;top_left_sets+=1
        fallback=0;ref.direct_lookup=True
        for pointer in (0,0x60007500):
            for return_default in (0,1):
                u.mem_write(0x8041ab74,struct.pack('>I',pointer))
                for reg,value in ((3,0),(4,return_default),(5,0)):
                    u.reg_write(R.UC_PPC_REG_0+reg,value)
                before=ref.break_calls;ref.call(0x800fd4a0)
                expected=pointer if return_default else 0
                assert u.reg_read(R.UC_PPC_REG_3)==expected
                assert ref.break_calls-before==int(return_default and not pointer)
                fallback+=1
        ref.direct_lookup=False
        rejected=0
        for width,height,x,y in ((0,8,1,1),(8,0,1,1),(32768,8,1,1),
                                 (8,32768,1,1),(8,8,math.nan,0),(8,8,0,math.inf)):
            uv=pair(17.25,18.5);out_flags=C.c_uint32(0x12345678)
            assert not lib.mw_feng_image_set_bottom_right(x,y,width,height,0,uv,C.byref(out_flags))
            assert list(uv)==[17.25,18.5] and out_flags.value==0x12345678;rejected+=1
        for bad in (math.nan,math.inf,-math.inf):
            uv=pair(bad,0);pixels=pair(17.25,18.5)
            assert not lib.mw_feng_image_get_bottom_right(uv,8,8,pixels)
            assert list(pixels)==[17.25,18.5];rejected+=1
        for bad in (math.nan,math.inf,-math.inf):
            data=Data();data.position[:]=[1,2,3];data.size[:]=[64,64,1]
            before=bytes(data)
            assert not lib.mw_feng_image_set_center(C.byref(data),bad,4)
            assert bytes(data)==before;rejected+=1
            assert not lib.mw_feng_image_set_top_left_y(C.byref(data),bad)
            assert bytes(data)==before;rejected+=1
            data.position[0]=bad;center=pair(17.25,18.5)
            assert not lib.mw_feng_image_get_center(C.byref(data),center)
            assert list(center)==[17.25,18.5];rejected+=1
    return {'source_sha256':HASHES['dol'],'texture_assignment_cases':setters,
            'pixel_uv_set_cases':uv_sets,'pixel_uv_get_cases':uv_gets,
            'zero_handle_default_lookup_cases':fallback,'invalid_contract_cases':rejected,
            'live_center_get_cases':center_gets,'scriptless_center_set_cases':center_sets,
            'scriptless_top_left_y_set_cases':top_left_sets,
            'bit_mismatches':0,'default_texture_key':'66994f4a',
            'limits':['UV metadata is caller-owned; complete archive search excluded',
                      'Texture reassignment preserves authored Size/UV and script data',
                      'Live pose setters are compared with scriptless objects, not all-script-base mutation',
                      'No image-size-valid field or automatic texture-size reset is invented']}


def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('dol',type=Path)
    p.add_argument('--cases',type=int,default=4096);p.add_argument('--output',type=Path);a=p.parse_args()
    if not 1<=a.cases<=100000:p.error('--cases must be1..100000')
    report=json.dumps(verify(a),indent=2)+'\n'
    if a.output:a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_text(report)
    print(report,end='')


if __name__=='__main__':main()
