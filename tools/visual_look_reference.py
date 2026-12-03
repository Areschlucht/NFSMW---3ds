#!/usr/bin/env python3
"""Compare recovered visual-look arithmetic with unchanged original GC code."""
import argparse
import ctypes as C
import json
from pathlib import Path
import random
import struct
import subprocess
import tempfile
from vehicle_ppc_reference import OriginalPpcReference,DOL_SHA256

ROOT=Path(__file__).resolve().parents[1]
class Looks(C.Structure):
    _fields_=[('data',C.c_void_p),('bytes',C.c_size_t),('count',C.c_uint32)]
class Look(C.Structure):
    _fields_=[('key',C.c_uint32),('name',C.c_char_p),('black_curve',C.c_float*16),('colour_curve',C.c_float*16),('detail_curve',C.c_float*16),('colour_tint',C.c_float*4),('black_intensity',C.c_float),('colour_intensity',C.c_float),('desaturation',C.c_float),('detail_intensity',C.c_float)]
class Constants(C.Structure):
    _fields_=[('desaturation',C.c_ubyte*4),('tint',C.c_ubyte*4),('glow',C.c_ubyte*4)]

def load(so):
    lib=C.CDLL(str(so))
    for name,args in [
        ('mw_original_visual_looks_open',[C.POINTER(Looks),C.c_void_p,C.c_size_t]),
        ('mw_original_visual_look_get',[C.POINTER(Looks),C.c_uint32,C.POINTER(Look)]),
        ('mw_original_visual_curve',[C.POINTER(C.c_float),C.c_float,C.POINTER(C.c_float)]),
        ('mw_original_visual_lookup',[C.POINTER(Look),C.c_bool,C.c_bool,C.c_void_p,C.c_size_t]),
        ('mw_original_visual_constants',[C.POINTER(Look),C.POINTER(Constants)])]:
        f=getattr(lib,name);f.argtypes=args;f.restype=C.c_bool
    return lib

def state(p):
    raw=bytearray(0x180)
    for offset,values in ((4,p.black_curve),(0x44,p.colour_curve),(0xa4,p.detail_curve),(0x94,p.colour_tint)):
        struct.pack_into('>'+str(len(values))+'f',raw,offset,*values)
    struct.pack_into('>4f',raw,0x84,p.black_intensity,p.colour_intensity,p.desaturation,0)
    return bytes(raw)

def verify(a):
    from unicorn import UC_HOOK_CODE
    from unicorn.ppc_const import UC_PPC_REG_1,UC_PPC_REG_3,UC_PPC_REG_MSR,UC_PPC_REG_PC
    raw=a.packet.read_bytes()
    with tempfile.TemporaryDirectory() as td:
        so=Path(td)/'look.so';subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-pedantic','-ffp-contract=off','-shared','-fPIC','-I'+str(ROOT/'include'),str(ROOT/'source_bmw/mw_original_visual_look.c'),'-lm','-o',str(so)],check=True)
        lib=load(so);buffer=C.create_string_buffer(raw);looks=Looks();assert lib.mw_original_visual_looks_open(C.byref(looks),buffer,len(raw))
        ref=OriginalPpcReference(a.dol.read_bytes());rng=random.Random(0x8010f15c);curves=0;tables=0;constants=0;profiles=[];swizzles=0
        def platform_boundary(uc,address,size,unused):
            if address==getattr(ref,'numeric_stop',None):uc.emu_stop();return
            if address in (0x8032301c,0x8031f4f0):
                from unicorn.ppc_const import UC_PPC_REG_LR
                uc.reg_write(UC_PPC_REG_PC,uc.reg_read(UC_PPC_REG_LR))
        ref.uc.hook_add(UC_HOOK_CODE,platform_boundary)
        for i in range(looks.count):
            p=Look();assert lib.mw_original_visual_look_get(C.byref(looks),i,C.byref(p));profiles.append(p.name.decode())
            for matrix in (p.black_curve,p.colour_curve,p.detail_curve):
                ref.uc.mem_write(ref.INSTANCE,struct.pack('>16f',*matrix));ref.allowed=((0x802e6548,0x802e65a8),)
                for t in (0.,1.,.5,*[rng.random()for _ in range(29)]):
                    native=C.c_float();assert lib.mw_original_visual_curve(matrix,t,C.byref(native))
                    expected=ref._call(0x802e6548,ref.INSTANCE,C.c_float(t).value)
                    if struct.pack('>f',native.value)!=struct.pack('>f',expected):raise ValueError(('Curve mismatch',p.name,t,native.value,expected))
                    curves+=1
            ref.uc.mem_write(ref.INSTANCE,state(p))
            modes=((False,False),(True,False),(False,True),(True,True))if i==0 else((False,False),)
            for black,colour in modes:
                output=C.create_string_buffer(16384);assert lib.mw_original_visual_lookup(C.byref(p),black,colour,output,len(output))
                table=0x81610000;u=ref.uc;u.mem_write(table,bytes(16384));u.mem_write(0x804723d8,struct.pack('>I',table))
                u.mem_write(0x8041b0f8,struct.pack('>I',black));u.mem_write(0x8041b100,struct.pack('>I',colour))
                u.reg_write(UC_PPC_REG_1,ref.STACK);u.reg_write(UC_PPC_REG_3,ref.INSTANCE);u.reg_write(UC_PPC_REG_MSR,0x2000)
                ref.allowed=((0x8010f184,0x8010f2e4),(0x802e6548,0x802e65a8));ref.write_ranges=((table,table+16384),);ref.numeric_stop=0x8010f2e0
                u.emu_start(0x8010f184,0x8010f2e0,count=1500000,timeout=30000000)
                if u.reg_read(UC_PPC_REG_PC)!=0x8010f2e0:raise ValueError('Original lookup execution budget exceeded')
                expected=bytes(u.mem_read(table,16384))
                if expected!=output.raw:
                    at=next(n for n,(x,y)in enumerate(zip(expected,output.raw))if x!=y)
                    raise ValueError(('Lookup mismatch',p.name,black,colour,at,expected[at],output.raw[at]))
                tables+=1
                if not black and not colour:
                    tiled=0x81620000;u.mem_write(tiled,bytes(16384));u.mem_write(0x804723d4,struct.pack('>I',tiled))
                    ref.allowed=((0x8010f2e0,0x8010f3a0),(0x8032301c,0x80323020),(0x8031f4f0,0x8031f4f4));ref.write_ranges=((tiled,tiled+16384),);ref.numeric_stop=0x8010f39c
                    u.emu_start(0x8010f2e0,0x8010f39c,count=250000,timeout=10000000)
                    if u.reg_read(UC_PPC_REG_PC)!=0x8010f39c:raise ValueError('Original GX swizzle budget exceeded')
                    gpu=bytes(u.mem_read(tiled,16384))
                    for y in range(64):
                        for x in range(64):
                            at=((y//4)*16+x//4)*64+((y%4)*4+x%4)*2;linear=(y*64+x)*4
                            # Source big-endian word0x00BBCC00 -> GX AR/GB planes.
                            decoded=bytes((gpu[at+1],gpu[at+32],gpu[at+33],gpu[at]))
                            wanted=bytes((expected[linear+1],expected[linear+2],0,0))
                            if decoded!=wanted:raise ValueError(('Original GPU channel mismatch',p.name,x,y,decoded.hex(),wanted.hex()))
                    swizzles+=1
            native=Constants();assert lib.mw_original_visual_constants(C.byref(p),C.byref(native))
            ref.allowed=((0x8010f080,0x8010f148),);ref.write_ranges=((0x8041b42c,0x8041b438),);ref.numeric_stop=0x8010f144
            u.reg_write(UC_PPC_REG_1,ref.STACK);u.reg_write(UC_PPC_REG_3,ref.INSTANCE);u.reg_write(UC_PPC_REG_MSR,0x2000)
            u.emu_start(0x8010f080,0x8010f144,count=1000,timeout=1000000)
            if u.reg_read(UC_PPC_REG_PC)!=0x8010f144:raise ValueError('Original constant conversion budget exceeded')
            expected=bytes(u.mem_read(0x8041b42c,12))
            if expected!=bytes(native.desaturation)+bytes(native.glow)+bytes(native.tint):raise ValueError(('GX constant mismatch',p.name,expected.hex()))
            constants+=1
        report=dict(dol_sha256=DOL_SHA256,profiles=profiles,curve_calls=curves,whole_lookup_tables=tables,lookup_texels=tables*4096,gx_constant_sets=constants,whole_original_gx_swizzles=swizzles,decoded_rgba='[black,colour,0,0]',mismatches=0,
            original_ranges=['cubic scalar802E6548..65A4','UpdateIndirectTexture8010F184..F2DC','RenderMWVisualLook constant conversion8010F080..F140'],
            scope='Source CPU curves/indirect table/constants only; no final GX sampling/composite or dynamic state proof')
        a.output.write_text(json.dumps(report,indent=2)+'\n');return report

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--dol',type=Path,required=True);p.add_argument('--packet',type=Path,required=True);p.add_argument('--output',type=Path,required=True)
    print(json.dumps(verify(p.parse_args()),indent=2))
