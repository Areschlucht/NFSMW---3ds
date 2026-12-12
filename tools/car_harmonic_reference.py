#!/usr/bin/env python3
"""Compare native harmonic RGBA channels with bounded original GC instructions.

GQR5/6/7 loads/stores use the original SDK initialization at8026B61C..63C.
Only those quantization modes and source-used paired instructions are modeled.
The host estimate oracle is pinned external Dolphin, never a runtime dependency.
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
from map_recovery_contact_reference import OriginalContactReference
from vehicle_dolphin_frsqrte import DolphinFrsqrteReference
from vehicle_dolphin_reciprocal import DolphinReciprocalReference
from vehicle_ppc_reference import DOL_SHA256

ROOT=Path(__file__).resolve().parents[1]
def f32(value):return C.c_float(value).value
class Pair(C.Structure):_fields_=[('x',C.c_float),('y',C.c_float)]
class Material(C.Structure):_fields_=[('cache',C.c_float*18),('key',C.c_uint32)]
class Context(C.Structure):_fields_=[('colour',C.c_float*16),('direction',C.c_float*16),('eye',C.c_float*4),('type',C.c_uint32)]
class Parameters(C.Structure):_fields_=[('alpha_min',C.c_float),('alpha_max',C.c_float),('light_scale',C.c_float),('specular_scale',C.c_float),('specular_scale_ingame',C.c_float),('mask',C.c_uint32),('hack_alpha',C.c_bool),('in_game',C.c_bool)]
class Prepared(C.Structure):_fields_=[('pairs',Pair*32),('local',C.c_float*32),('mask',C.c_uint32),('in_game',C.c_bool),('ready',C.c_bool)]
class Vertex(C.Structure):_fields_=[('position',C.c_int16*3),('normal',C.c_int8*3)]
class Channels(C.Structure):_fields_=[('colour0',C.c_uint8*4),('colour1',C.c_uint8*4)]


class HarmonicReference(OriginalContactReference):
    def __init__(self,raw,sqrt,reciprocal):
        super().__init__(raw,sqrt);self.reciprocal=reciprocal;self.extra_allowed=((0x80109358,0x80109b70),)
        self.libm=C.CDLL('libm.so.6');self.libm.fmaf.argtypes=[C.c_float]*3;self.libm.fmaf.restype=C.c_float
    def _hook(self,u,address,size,data):
        from unicorn import ppc_const as r
        w=struct.unpack('>I',bytes(u.mem_read(address,4)))[0];op=w>>26
        d,a,b,c=((w>>i)&31 for i in(21,16,11,6));xo=(w>>1)&1023;short=xo&31
        if not 0x80109358<=address<0x80109b70:raise ValueError(f'Harmonic source escaped {address:08x}')
        if address==0x80109a94:self.last_pairs=[self.pair(i)for i in range(32)]
        if op in(56,60) and(w>>12)&7:
            q=(w>>12)&7;disp=w&4095;disp-=4096 if disp&2048 else 0
            at=(u.reg_read(r.UC_PPC_REG_0+a)if a else 0)+disp;single=(w>>15)&1;count=1 if single else 2
            if op==56:
                if q==5:values=struct.unpack('>'+str(count)+'h',bytes(u.mem_read(at,count*2)));scale=2048
                elif q==7:values=struct.unpack('>'+str(count)+'b',bytes(u.mem_read(at,count)));scale=64
                else:raise ValueError(('Unsupported harmonic source load quantization',q))
                self.putpair(d,tuple(v/scale for v in values)+( (1.,)if single else ()))
            else:
                if q!=6:raise ValueError(('Unsupported harmonic store quantization',q))
                values=self.pair(d)[:count]
                if any(not math.isfinite(v)for v in values):raise ValueError('Nonfinite original output before quantization')
                u.mem_write(at,bytes(max(0,min(255,math.trunc(v*128)))for v in values))
            u.reg_write(r.UC_PPC_REG_PC,address+4);return
        if op==4:
            pa,pb,pc=self.pair(a),self.pair(b),self.pair(c)
            if xo==72:values=pb
            elif xo in(528,560,592,624):
                values=(pa[0 if xo in(528,560)else 1],pb[0 if xo in(528,592)else 1])
            elif short==20:values=tuple(f32(pa[i]-pb[i])for i in range(2))
            elif short==21:values=tuple(f32(pa[i]+pb[i])for i in range(2))
            elif short==25:values=tuple(f32(pa[i]*pc[i])for i in range(2))
            elif short in(12,13):values=tuple(f32(pa[i]*pc[short-12])for i in range(2))
            elif short==10:values=(f32(pa[0]+pb[1]),f32(pc[1]))
            elif short==23:values=tuple(pc[i]if pa[i]>=0 else pb[i]for i in range(2))
            elif short==24:values=tuple(self.reciprocal.estimate(v)for v in pb)
            elif short==26:values=tuple(f32(self.sqrt_reference.estimate(v))for v in pb)
            elif short in(14,15,29):
                lane=None if short==29 else short-14
                values=tuple(self.libm.fmaf(pa[i],pc[i if lane is None else lane],pb[i])for i in range(2))
            else:raise ValueError(('Unsupported harmonic paired operation',hex(w)))
            self.putpair(d,values);u.reg_write(r.UC_PPC_REG_PC,address+4);return
        # Gekko scalar single arithmetic broadcasts its result to both lanes.
        if op==59:
            fa,fb,fc=self.floating(a),self.floating(b),self.floating(c)
            if short==20:v=f32(fa-fb)
            elif short==21:v=f32(fa+fb)
            elif short==25:v=f32(fa*fc)
            elif short==29:v=self.libm.fmaf(fa,fc,fb)
            else:raise ValueError(('Unsupported harmonic scalar single',hex(w)))
            self.putpair(d,(v,v));u.reg_write(r.UC_PPC_REG_PC,address+4);return
        if op==63 and xo==12:
            v=f32(self.floating(b));self.putpair(d,(v,v));u.reg_write(r.UC_PPC_REG_PC,address+4);return
        return super()._hook(u,address,size,data)
    def shade(self,cache,key,context,vertex,parameters):
        from unicorn import ppc_const as r
        u=self.u;self.pair1={};u.mem_write(0x60000100,bytes(8));u.mem_write(0x60000200,bytes(8))
        u.mem_write(0x60000300,struct.pack('>3h',*vertex.position));u.mem_write(0x60000400,struct.pack('>3bB',*vertex.normal,0));u.mem_write(0x60000500,bytes(3))
        u.mem_write(0x60000600,struct.pack('>4I',0x60000700,0,0,key));u.mem_write(0x60000700,cache)
        packed=struct.pack('>I',context.type)+struct.pack('>32f',*context.colour,*context.direction)+bytes(64)+struct.pack('>4f',*context.eye)+bytes(80)
        assert len(packed)==292;u.mem_write(0x60000800,packed)
        u.mem_write(0x7000ff08,struct.pack('>2I',0x60000600,0x60000800))
        u.mem_write(0x8047ff04,struct.pack('>I',6 if parameters.in_game else 3))
        u.mem_write(0x8041b11c,struct.pack('>f',parameters.light_scale));u.mem_write(0x8041b120,struct.pack('>f',parameters.specular_scale))
        u.mem_write(0x8041b124,struct.pack('>I2f',int(parameters.hack_alpha),parameters.alpha_min,parameters.alpha_max))
        u.mem_write(0x8041b134,struct.pack('>f',parameters.specular_scale_ingame));u.mem_write(0x8041b108,struct.pack('>4I',*[int(bool(parameters.mask&(1<<i)))for i in range(4)]))
        for reg,value in ((r.UC_PPC_REG_1,0x7000ff00),(r.UC_PPC_REG_3,0x60000100),(r.UC_PPC_REG_4,0x60000200),(r.UC_PPC_REG_5,1),(r.UC_PPC_REG_6,0x60000300),(r.UC_PPC_REG_7,0x60000400),(r.UC_PPC_REG_8,0x60000500),(r.UC_PPC_REG_9,0x20),(r.UC_PPC_REG_10,1),(r.UC_PPC_REG_LR,0x6000fff0)):
            u.reg_write(reg,value)
        u.emu_start(0x80109358,0x6000fff0,count=4096,timeout=1000000)
        if u.reg_read(r.UC_PPC_REG_PC)!=0x6000fff0:raise ValueError('Original harmonic source call budget exceeded')
        self.last_source_local=struct.unpack('>32f',bytes(u.mem_read(0x7000ff00-0x170,128)))
        return bytes(u.mem_read(0x60000100,4))+bytes(u.mem_read(0x60000200,4))


def verify(a):
    cache_data=json.loads(a.caches.read_text());directions=json.loads(a.directions.read_text())
    with tempfile.TemporaryDirectory() as td,DolphinFrsqrteReference(a.dolphin) as sqrt,DolphinReciprocalReference(a.dolphin) as reciprocal:
        binary=Path(td)/'harmonic.so'
        subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-pedantic','-ffp-contract=off','-DMW_CAR_HARMONIC_DIAGNOSTIC','-shared','-fPIC','-I'+str(ROOT/'include'),*[str(ROOT/'source_bmw'/f)for f in('mw_original_car_harmonic.c','mw_gekko_math.c','mw_gekko_reciprocal.c')],'-lm','-o',str(binary)],check=True)
        lib=C.CDLL(str(binary));lib.mw_car_harmonic_parameters.argtypes=[C.POINTER(Parameters),C.c_bool];lib.mw_car_harmonic_prepare.argtypes=[C.POINTER(Prepared),C.POINTER(Material),C.POINTER(Context),C.POINTER(Parameters)];lib.mw_car_harmonic_prepare.restype=C.c_bool
        lib.mw_car_harmonic_vertex.argtypes=[C.POINTER(Prepared),C.POINTER(Vertex),C.POINTER(Channels)];lib.mw_car_harmonic_vertex.restype=C.c_bool
        ref=HarmonicReference(a.dol.read_bytes(),sqrt,reciprocal);rng=random.Random(0x80109358);cases=0;fixtures=[]
        material_rows=cache_data['records'][:a.materials]
        for row in material_rows:
            cache=bytes.fromhex(row['cache_be_hex']);m=Material((C.c_float*18)(*struct.unpack_from('>18f',cache)),int(row['key'],16))
            for case in range(a.cases):
                c=Context();profile=directions['profiles'][case%2]
                for light in range(3):
                    c.colour[light*4:light*4+4]=profile['colour_rows'][light*4:light*4+4]
                    for axis in range(3):c.direction[axis*4+light]=profile['directions_source'][light][axis]
                c.eye[:]=[4,-2,3,0]if not case else [rng.uniform(-20,20)for _ in range(3)]+[0]
                v=Vertex((C.c_int16*3)(*[rng.randrange(-5000,5000)for _ in range(3)]),(C.c_int8*3)(*[rng.randrange(-64,65)for _ in range(3)]))
                p=Parameters();lib.mw_car_harmonic_parameters(C.byref(p),case%2==0)
                if case%7==6:p.hack_alpha=True;p.alpha_min=.2;p.alpha_max=.8
                if case%11==10:p.mask=rng.randrange(16)
                prepared=Prepared();actual=Channels();assert lib.mw_car_harmonic_prepare(C.byref(prepared),C.byref(m),C.byref(c),C.byref(p))
                expected=ref.shade(cache,m.key,c,v,p);okay=lib.mw_car_harmonic_vertex(C.byref(prepared),C.byref(v),C.byref(actual))
                if not okay or bytes(actual)!=expected:
                    debug=(C.c_float*64).in_dll(lib,'mw_car_harmonic_debug_pairs')
                    debug_local=(C.c_float*32).in_dll(lib,'mw_car_harmonic_debug_local')
                    print('Source scratch vs native factor',ref.last_source_local[31],debug_local[31],flush=True)
                    print('Final pair differences',[(i,ref.last_pairs[i],list(debug[i*2:i*2+2]))for i in range(32)if list(ref.last_pairs[i])!=list(debug[i*2:i*2+2])],flush=True)
                    raise ValueError(('Harmonic channel mismatch',row['name'],case,list(v.position),list(v.normal),expected.hex(),bytes(actual).hex(),okay))
                fixtures.append(struct.pack('<I18fI36f5fI2B2x3h3bB',m.key,*m.cache,c.type,*c.colour,*c.direction,*c.eye,
                    p.alpha_min,p.alpha_max,p.light_scale,p.specular_scale,p.specular_scale_ingame,p.mask,int(p.hack_alpha),int(p.in_game),*v.position,*v.normal,0)+expected)
                assert len(fixtures[-1])==270
                cases+=1
        fixture=struct.pack('<4s2I',b'NHQ1',cases,270)+b''.join(fixtures);a.output.with_suffix('.nhq').write_bytes(fixture)
        report=dict(dol_sha256=DOL_SHA256,materials=len(material_rows),cases=cases,original='epCalculateLocalDirectionalPOS1680109358',output='Both exact RGBA8 raster channels including source dirty marker',mismatches=0,fixture_sha256=hashlib.sha256(fixture).hexdigest())
        a.output.write_text(json.dumps(report,indent=2)+'\n');return report


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--dol',type=Path,required=True);p.add_argument('--dolphin',type=Path,required=True);p.add_argument('--caches',type=Path,required=True);p.add_argument('--directions',type=Path,required=True);p.add_argument('--output',type=Path,required=True);p.add_argument('--materials',type=int,default=156);p.add_argument('--cases',type=int,default=16)
    print(json.dumps(verify(p.parse_args()),indent=2))
