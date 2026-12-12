#!/usr/bin/env python3
"""Compare native GC fog setup/arguments with bounded original instructions.

No renderer or original assets are embedded in the port. The currently located
weather packet is audited separately; its bloom regions are not fog volumes.
"""
import argparse
import ctypes as C
import hashlib
import json
from pathlib import Path
import random
import struct
import subprocess
import tempfile
from vehicle_ppc_reference import OriginalPpcReference,DOL_SHA256

ROOT=Path(__file__).resolve().parents[1]
WEATHER_PART_SHA='f872c188463fe4b32c3efbc410ba128b079ed000f93eb3022684d65ddb91057b'
class Region(C.Structure):
    _fields_=[('falloff',C.c_float),('falloff_x',C.c_float),('falloff_y',C.c_float),
        ('distance_start',C.c_float),('distance_power',C.c_float),('distance_color',C.c_uint32)]
class Params(C.Structure):
    _fields_=[('start',C.c_float),('end',C.c_float),('intensity',C.c_float),
        ('falloff_y',C.c_float),('color',C.c_ubyte*4)]
class Gx(C.Structure):
    _fields_=[('type',C.c_uint32),('start',C.c_float),('end',C.c_float),
        ('near_z',C.c_float),('far_z',C.c_float),('color',C.c_ubyte*4)]

def params_be(p):
    return struct.pack('>4f',p.start,p.end,p.intensity,p.falloff_y)+bytes(p.color)

def weather_audit(path):
    raw=path.read_bytes()
    if hashlib.sha256(raw).hexdigest()!=WEATHER_PART_SHA:raise ValueError('Original weather archive part differs')
    at=0x52d800;kind,size=struct.unpack_from('<2I',raw,at);payload=(at+0x17)&~15
    version,count=struct.unpack_from('<2I',raw,payload+8)
    if (kind,size,version,count)!=(0x34250,10028,2,61):raise ValueError('Original weather packet differs')
    rows=[]
    for i in range(count):
        r=raw[payload+16+i*164:payload+16+(i+1)*164]
        name=r[8:72].split(b'\0',1)[0].decode('ascii');typ=struct.unpack_from('<I',r,72)[0]
        rows.append(dict(name=name,type=typ))
    return dict(part_sha256=WEATHER_PART_SHA,chunk_offset=at,chunk_sha256=hashlib.sha256(raw[at:at+size+8]).hexdigest(),
        version=version,count=count,region_fog_count=sum(r['type']==1 for r in rows),
        region_bloom_count=sum(r['type']==8 for r in rows),rows=rows,
        scope='This located original packet only; not a claim that every dynamic/streaming producer has been recovered')

def verify(a):
    from unicorn.ppc_const import UC_PPC_REG_1,UC_PPC_REG_3,UC_PPC_REG_4,UC_PPC_REG_30,UC_PPC_REG_31,UC_PPC_REG_PC,UC_PPC_REG_MSR,UC_PPC_REG_FPR1
    with tempfile.TemporaryDirectory(prefix='nfsmw-original-fog-') as td:
        so=Path(td)/'fog.so'
        subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-pedantic','-ffp-contract=off','-shared','-fPIC',
            '-I'+str(ROOT/'include'),str(ROOT/'source_bmw/mw_original_fog.c'),'-lm','-o',str(so)],check=True)
        lib=C.CDLL(str(so));lib.mw_original_fog_setup.argtypes=[C.POINTER(Region),C.POINTER(Params),C.POINTER(Params)];lib.mw_original_fog_setup.restype=C.c_bool
        lib.mw_original_fog_gx.argtypes=[C.POINTER(Params),C.c_bool,C.POINTER(Gx)];lib.mw_original_fog_gx.restype=C.c_bool
        ref=OriginalPpcReference(a.dol.read_bytes());u=ref.uc;ref.allowed=((0x8010873c,0x80108880),(0x801088bc,0x801088ec),(0x80108914,0x80108940))
        ref.write_ranges=((0x80472160,0x80472174),)
        rng=random.Random(0x80108710);cases=0;inactive=0;gx_cases=0
        source_inputs=[[0,0,0,0,0,0],[.62,.31,1.3,212,.74,0x806e694b],[1,1,1,0,1,0xff123456],
            [0,0,0,0,.000005,0x80123456],[-1,0,0,0,.000005,0x80123456]]
        source_inputs += [[rng.uniform(-1,2),rng.random(),rng.uniform(0,4),rng.uniform(0,1000),rng.uniform(-1,4),rng.getrandbits(32)]for _ in range(507)]
        for values in source_inputs:
            r=Region(*values);old=Params(rng.uniform(0,10),rng.uniform(20,1000),rng.uniform(0,255),rng.random(),(C.c_ubyte*4)(*[rng.randrange(256)for _ in range(4)]));out=Params()
            assert lib.mw_original_fog_setup(C.byref(r),C.byref(old),C.byref(out))
            u.mem_write(0x804a4fbc,struct.pack('>5fI',r.falloff,r.falloff_x,r.falloff_y,r.distance_start,r.distance_power,r.distance_color)+bytes(4))
            u.mem_write(0x80472160,params_be(old));u.mem_write(ref.STACK,bytes(0x100))
            u.reg_write(UC_PPC_REG_1,ref.STACK);u.reg_write(UC_PPC_REG_30,0x804a0000);u.reg_write(UC_PPC_REG_31,0x804a4fbc);u.reg_write(UC_PPC_REG_MSR,0x2000)
            u.emu_start(0x8010873c,0x80108880,count=512,timeout=1000000)
            assert u.reg_read(UC_PPC_REG_PC)==0x80108880
            expected=bytes(u.mem_read(0x80472160,20));actual=params_be(out)
            if actual!=expected:raise ValueError(('Original setup mismatch',values,actual.hex(),expected.hex()))
            cases+=1;inactive+=out.intensity==0
            for enabled in (False,True):
                gx=Gx();assert lib.mw_original_fog_gx(C.byref(out),enabled,C.byref(gx))
                u.mem_write(0x80472160,actual)
                start,end=(0x80108914,0x80108940)if enabled else (0x801088bc,0x801088ec)
                u.reg_write(UC_PPC_REG_1,ref.STACK);u.reg_write(UC_PPC_REG_MSR,0x2000);u.emu_start(start,end,count=64,timeout=1000000)
                assert u.reg_read(UC_PPC_REG_PC)==end
                source_floats=[]
                for i in range(4):source_floats.append(struct.unpack('>d',struct.pack('>Q',u.reg_read(UC_PPC_REG_FPR1+i)))[0])
                source_color=bytes(u.mem_read(u.reg_read(UC_PPC_REG_4),4))
                if gx.type!=u.reg_read(UC_PPC_REG_3)or struct.pack('>4f',gx.start,gx.end,gx.near_z,gx.far_z)!=struct.pack('>4f',*source_floats)or bytes(gx.color)!=source_color:
                    raise ValueError('Original GX argument mismatch')
                gx_cases+=1
        # Execute the complete original region query with a genuinely empty
        # REGION_FOG list, then the complete original setup that calls it.
        ref.allowed=((0x802c1640,0x802c1af8),(0x80108710,0x80108894))
        ref.write_ranges=((ref.INSTANCE,ref.INSTANCE+28),(0x80437100,0x8043710c),(0x804a4fbc,0x804a4fd8),(0x80472160,0x80472174))
        head=0x804a4cb8;u.mem_write(head,struct.pack('>2I',head,head));u.mem_write(0x80438aac,bytes(4))
        view=0x81604000;camera=0x81605000;u.mem_write(view,bytes(0x100));u.mem_write(view+0x38,struct.pack('>I',camera));u.mem_write(camera,bytes(0x100))
        u.mem_write(ref.INSTANCE,bytes(28));u.reg_write(UC_PPC_REG_3,ref.INSTANCE);u.reg_write(UC_PPC_REG_4,view)
        from unicorn.ppc_const import UC_PPC_REG_5,UC_PPC_REG_6
        u.reg_write(UC_PPC_REG_5,1);u.reg_write(UC_PPC_REG_6,0)
        ref._call(0x802c1640,ref.INSTANCE,r4=view)
        region_bytes=bytes(u.mem_read(ref.INSTANCE,24));assert region_bytes==bytes(20)+bytes.fromhex('80000000')
        u.mem_write(0x80472160,bytes(20));ref._call(0x80108710,view)
        assert bytes(u.mem_read(0x80472160,20))==bytes(20)
    report=dict(dol_sha256=DOL_SHA256,setup_cases=cases,inactive_strength_cases=inactive,gx_argument_cases=gx_cases,
        setup_bitwise_mismatches=0,gx_argument_mismatches=0,whole_empty_region_query=True,whole_empty_region_setup=True,
        boundaries=['Setup fragment starts after typed CalculateRegionInfo output','GX comparisons stop before actual hardware call',
            'No depth/fog coefficient quantization or framebuffer parity claimed'])
    if a.weather_part:report['located_weather_packet']=weather_audit(a.weather_part)
    a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_text(json.dumps(report,indent=2)+'\n');return report

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--dol',type=Path,required=True);p.add_argument('--weather-part',type=Path);p.add_argument('--output',type=Path,required=True)
    report=verify(p.parse_args());print(json.dumps({k:v for k,v in report.items()if k!='located_weather_packet'},indent=2))
