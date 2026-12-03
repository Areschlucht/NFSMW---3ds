#!/usr/bin/env python3
"""Original CARSHADOW numeric producer and collider-leaf comparisons.

Original renderer submission is captured at typed strip/vertex/color/UV calls.
No original geometry/ground arithmetic is patched or replaced. Paired-single
operations use the existing bounded offline reference semantics.
"""
import argparse
import ctypes as C
import json
import math
from pathlib import Path
import random
import struct
import subprocess
import tempfile
from source_wheel_world_reference import OriginalWheelWorldReference
from vehicle_dolphin_frsqrte import DolphinFrsqrteReference
from vehicle_ppc_reference import DOL_SHA256

ROOT=Path(__file__).resolve().parents[1]
class Face(C.Structure):
    _fields_=[('point0',C.c_float*3),('surface',C.c_uint32),('point1',C.c_float*3),('flags',C.c_uint32),
              ('point2',C.c_float*3),('surface_index',C.c_uint8),('attributes',C.c_uint8),('reserved',C.c_uint16)]
class Position(C.Structure):
    _fields_=[('face',Face),('flags',C.c_uint32),('offset',C.c_float),('surface',C.c_uint32)]
class State(C.Structure):
    _fields_=[('world',Position),('height',C.c_float),('altitude',C.c_float),('plane',C.c_float*3)]
class Sun(C.Structure):
    _fields_=[('key',C.c_uint32),('name',C.c_char_p),('position',C.c_float*3),('shadow',C.c_float*3)]
class Input(C.Structure):
    _fields_=[('position',C.c_float*3),('low',C.c_float*3),('high',C.c_float*3),('matrix',C.c_float*16),
              ('light_matrix',C.c_float*16),('sun',C.POINTER(Sun)),('flow',C.c_uint32),('type',C.c_uint32),
              ('special_scale',C.c_float),('collider',C.c_bool),('texture',C.c_bool)]
class Geometry(C.Structure):
    _fields_=[('positions',(C.c_float*3)*16),('uv',(C.c_float*2)*16),('rgba',C.c_uint32),
              ('rejected',C.c_uint32*4),('mask',C.c_uint32),('queries',C.c_uint32)]
class Terrain(C.Structure):_fields_=[('faces',C.POINTER(Face)),('count',C.c_size_t)]
Ground=C.CFUNCTYPE(C.c_bool,C.c_void_p,C.POINTER(Position),C.POINTER(C.c_float),C.c_bool,C.POINTER(C.c_float))

def face_bytes(f):
    return struct.pack('>3fI3fI3fBBH',*f.point0,f.surface,*f.point1,f.flags,*f.point2,f.surface_index,f.attributes,f.reserved)
def position_bytes(p):return face_bytes(p.face)+struct.pack('>IfI',p.flags,p.offset,p.surface)
def same(a,b):return struct.pack('>'+str(len(a))+'f',*a)==struct.pack('>'+str(len(b))+'f',*b)

class Reference(OriginalWheelWorldReference):
    CRI=0x60004000
    MATRIX=0x60009000
    LIGHT=0x60009100
    POINT=0x60009200
    def __init__(self,*args):
        super().__init__(*args)
        self.extra_allowed+=((0x802cfe08,0x802d0760),(0x80060ac0,0x80060b8c),(0x80041b14,0x80041b34),
            (0x8010abcc,0x8010ac40),(0x8005e070,0x8005e090),(0x80308da0,0x80308f20),
            (0x80193408,0x80193498),(0x8019321c,0x80193238),(0x80329e28,0x8032a3f8),
            (0x8010ab28,0x8010ab58),(0x8005d5e4,0x8005d604),(0x8010b5c4,0x8010b5fc),
            (0x802cc490,0x802cc4c8))
        self.u.reg_write(self.reg.UC_PPC_REG_13,0x80506dc0)
        self.capturing=False
    def _hook(self,u,pc,size,user):
        if self.capturing:
            r=self.reg
            if pc==0x80308044:self.queries+=1
            if pc==0x80314950:
                at=u.reg_read(r.UC_PPC_REG_3);n=u.reg_read(r.UC_PPC_REG_5)
                if n!=16:raise ValueError('Unexpected original shadow memset')
                u.mem_write(at,bytes(n));u.reg_write(r.UC_PPC_REG_PC,u.reg_read(r.UC_PPC_REG_LR));return
            if pc in (0x8010e928,0x8010e908,0x8010e8c8,0x8010e8e8,0x8010e948):
                if pc==0x8010e928:self.strips.append([]);u.reg_write(r.UC_PPC_REG_3,1)
                elif pc==0x8010e908:self.strips[-1].append(dict(position=struct.unpack('>3f',u.mem_read(u.reg_read(r.UC_PPC_REG_3),12))))
                elif pc==0x8010e8c8:self.strips[-1][-1]['rgba']=u.reg_read(r.UC_PPC_REG_3)
                elif pc==0x8010e8e8:self.strips[-1][-1]['uv']=(self.floating(1),self.floating(2))
                u.reg_write(r.UC_PPC_REG_PC,u.reg_read(r.UC_PPC_REG_LR));return
        return super()._hook(u,pc,size,user)
    def matrices(self,render,scale,position):
        u=self.u;r=self.reg
        u.mem_write(0x60009300,struct.pack('>16f',*render));u.mem_write(0x804a6644,struct.pack('>16f',*scale))
        self._run(0x80329e5c,0x6000fff0,[(r.UC_PPC_REG_3,0x60009300),(r.UC_PPC_REG_4,self.MATRIX)])
        self._run(0x8010ab28,0x6000fff0,[(r.UC_PPC_REG_3,self.MATRIX),(r.UC_PPC_REG_4,0x804a6644),(r.UC_PPC_REG_5,self.MATRIX)])
        u.mem_write(0x7000f008,struct.pack('>3f',*position))
        self._run(0x802cc490,0x802cc4c8,[(r.UC_PPC_REG_27,self.MATRIX),(r.UC_PPC_REG_26,self.CRI)])
        self._run(0x8005d5e4,0x6000fff0,[(r.UC_PPC_REG_3,self.LIGHT),(r.UC_PPC_REG_4,self.MATRIX)])
        return struct.unpack('>16f',u.mem_read(self.MATRIX,64)),struct.unpack('>16f',u.mem_read(self.LIGHT,64))
    def produce(self,si,inp,faces):
        u=self.u;r=self.reg;cri=self.CRI
        self._triangles(b''.join(face_bytes(f)for f in faces))
        u.mem_write(cri,bytes(0x1800));u.mem_write(cri+0x38,struct.pack('>I',0x60002000 if inp.collider else 0))
        u.mem_write(cri+0x3c,position_bytes(si.world));u.mem_write(cri+0x78,struct.pack('>I',0x60008100))
        u.mem_write(0x60008100,struct.pack('>I',inp.type));u.mem_write(cri+0x84,struct.pack('>3f',*inp.low))
        u.mem_write(cri+0x94,struct.pack('>3f',*inp.high));u.mem_write(cri+0xc4,struct.pack('>I',0x60008200 if inp.texture else 0))
        u.mem_write(cri+0x116c,struct.pack('>f',si.height))
        u.mem_write(0x8047ff04,struct.pack('>I',inp.flow));u.mem_write(0x804375fc,struct.pack('>f',si.altitude))
        u.mem_write(0x8043760c,struct.pack('>f',inp.special_scale));u.mem_write(0x804a677c,struct.pack('>3f',*si.plane))
        u.mem_write(0x8041ab8c,struct.pack('>I',0x60008000 if inp.sun else 0))
        if inp.sun:u.mem_write(0x60008000,bytes(32)+struct.pack('>6f',*inp.sun.contents.position,*inp.sun.contents.shadow))
        u.mem_write(self.MATRIX,struct.pack('>16f',*inp.matrix));u.mem_write(self.LIGHT,struct.pack('>16f',*inp.light_matrix))
        u.mem_write(self.POINT,struct.pack('>3f',*inp.position));u.mem_write(0x7000f000,bytes(0x1000))
        for reg,value in [(r.UC_PPC_REG_1,0x7000f000),(r.UC_PPC_REG_3,cri),(r.UC_PPC_REG_4,0x60008200),
            (r.UC_PPC_REG_5,self.POINT),(r.UC_PPC_REG_6,self.MATRIX),(r.UC_PPC_REG_7,self.LIGHT),(r.UC_PPC_REG_8,self.MATRIX)]:u.reg_write(reg,value)
        self.strips=[];self.queries=0;self.instructions=0;self.pair1={};self.capturing=True
        try:u.emu_start(0x802cfe08,0x802d0760,timeout=5000000,count=1000000)
        finally:self.capturing=False
        if u.reg_read(r.UC_PPC_REG_PC)!=0x802d0760:raise ValueError('Original ambient shadow budget exceeded')
        return dict(positions=[struct.unpack('>3f',u.mem_read(0x7000f078+i*16,12))for i in range(16)],
            uv=[struct.unpack('>2f',u.mem_read(0x7000f178+i*8,8))for i in range(16)],
            row_rejected=struct.unpack('>4I',u.mem_read(0x7000f068,16)),strips=self.strips,queries=self.queries,
            world=bytes(u.mem_read(cri+0x3c,60)),height=struct.unpack('>f',u.mem_read(cri+0x116c,4))[0],
            altitude=struct.unpack('>f',u.mem_read(0x804375fc,4))[0],plane=struct.unpack('>3f',u.mem_read(0x804a677c,12)))

def verify(a):
    with tempfile.TemporaryDirectory() as td,DolphinFrsqrteReference(a.dolphin) as estimate:
        so=Path(td)/'shadow.so'
        sources=['mw_original_ambient_shadow.c','mw_original_sun.c','mw_gekko_math.c','mw_nis_director.c','mw_nis.c']
        subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-ffp-contract=off','-shared','-fPIC',
            '-I'+str(ROOT/'include'),*[str(ROOT/'source_bmw'/f)for f in sources],'-lm','-o',str(so)],check=True)
        lib=C.CDLL(str(so));lib.mw_original_ambient_shadow_produce.argtypes=[C.POINTER(State),C.POINTER(Input),Ground,C.c_void_p,C.POINTER(Geometry)]
        lib.mw_original_ambient_shadow_produce.restype=C.c_bool
        lib.mw_original_ambient_shadow_default_scale.argtypes=[C.POINTER(C.c_float)];lib.mw_original_ambient_shadow_default_scale.restype=C.c_bool
        lib.mw_original_ambient_shadow_bind_matrices.argtypes=[C.POINTER(Input),C.POINTER(C.c_float),C.POINTER(C.c_float)]
        lib.mw_original_ambient_shadow_bind_matrices.restype=C.c_bool
        ground=Ground(('mw_original_ambient_shadow_collider_ground',lib))
        ref=Reference(a.dol.read_bytes(),estimate);rng=random.Random(0x802cfdbc);cases=0;strips=0;queries=0;miss_rows=0
        default_scale=(C.c_float*16)();assert lib.mw_original_ambient_shadow_default_scale(default_scale)
        ref._run(0x80329e28,0x6000fff0,[(ref.reg.UC_PPC_REG_3,0x804a6644)])
        if not same(default_scale,struct.unpack('>16f',ref.u.mem_read(0x804a6644,64))):raise ValueError('Original CarScaleMatrix initializer mismatch')
        matrix_cases=0
        for case in range(256):
            inp=Input();inp.position[:]=[rng.uniform(-4000,4000),rng.uniform(-4000,4000),rng.uniform(-50,500)]
            angle=case*.17;c=math.cos(angle);s=math.sin(angle);tilt=(case%7-3)*.07;p=math.cos(tilt);q=math.sin(tilt)
            render=(C.c_float*16)(c,s,0,0,-s*p,c*p,q,0,s*q,-c*q,p,0,*inp.position,1)
            scale=(C.c_float*16)(*default_scale)
            if case%3==0:scale[0]=.95;scale[5]=1.05;scale[10]=1.125
            if not lib.mw_original_ambient_shadow_bind_matrices(C.byref(inp),render,scale):raise ValueError(('Native matrix binding rejected',case))
            expected=ref.matrices(render,scale,inp.position)
            if not same(inp.matrix,expected[0]) or not same(inp.light_matrix,expected[1]):
                raise ValueError(('Matrix binding mismatch',case,list(inp.matrix),expected[0],list(inp.light_matrix),expected[1]))
            matrix_cases+=1
        for case in range(a.cases):
            inp=Input();inp.flow=(3,6,6,5)[case%4];inp.type=4 if case%7==0 else 0
            inp.special_scale=1.5 if inp.type==4 else 1;inp.texture=case%11!=0;inp.collider=case%13!=0
            if not inp.collider and inp.flow==6:inp.flow=5 # null-collider global query is a separate provider
            inp.low[:]=[-2.2,-.91,-.6];inp.high[:]=[2.15,.88,.75]
            inp.position[:]=[rng.uniform(-20,20),rng.uniform(-20,20),rng.uniform(.1,10)]
            angle=case*.17;c=math.cos(angle);s=math.sin(angle);tilt=(case%7-3)*.07
            p=math.cos(tilt);q=math.sin(tilt)
            inp.matrix[:]=[c,s,0,0,-s*p,c*p,q,0,s*q,-c*q,p,0,*inp.position,1]
            inp.light_matrix[:]=[c,s,0,0,-s,c,0,0,0,0,1,0,*inp.position,1]
            sun=Sun();sun.shadow[:]=[5300,-3550,3000];sun.position[:]=sun.shadow[:]
            if case%5:inp.sun=C.pointer(sun)
            source=State();source.height=0;source.altitude=(case%14)-2;source.world.offset=.5;source.plane[:]=[0,0,1]
            if case%9==0:source.world.flags=0xffff
            # Authored numeric input boundary; compare actual source triangle
            # selection/normal/height, including sloping and missing faces.
            faces=(Face*2)()
            slope=(case%5-2)*.025
            for f,verts in zip(faces,[((-100,-100),(-100,100),(100,-100)),((100,-100),(-100,100),(100,100))]):
                for field,(x,z) in zip(('point0','point1','point2'),verts):getattr(f,field)[:]=[x,slope*x,z]
                f.surface=0x12345678;f.attributes=4
            terrain=Terrain(faces,0 if case%17==0 else len(faces))
            native=State.from_buffer_copy(source);actual=Geometry()
            if not lib.mw_original_ambient_shadow_produce(C.byref(native),C.byref(inp),ground,C.byref(terrain),C.byref(actual)):
                raise ValueError(('Native shadow rejected',case))
            expected=ref.produce(source,inp,faces[:terrain.count])
            for i in range(16):
                if not same(actual.positions[i],expected['positions'][i]):raise ValueError(('Position mismatch',case,i,list(actual.positions[i]),expected['positions'][i]))
                if not same(actual.uv[i],expected['uv'][i]):raise ValueError(('UV mismatch',case,i))
            if list(actual.rejected)!=list(expected['row_rejected']):raise ValueError(('Row rejection mismatch',case,list(actual.rejected),expected['row_rejected']))
            if position_bytes(native.world)!=expected['world']:raise ValueError(('World state mismatch',case,position_bytes(native.world).hex(),expected['world'].hex()))
            if not same([native.height,native.altitude,*native.plane],[expected['height'],expected['altitude'],*expected['plane']]):
                raise ValueError(('Owner state mismatch',case,[native.height,native.altitude,*native.plane],expected))
            expected_rows=[r for r in range(3)if actual.mask&(1<<r)]
            if len(expected_rows)!=len(expected['strips']):raise ValueError(('Strip count mismatch',case,actual.mask,len(expected['strips']),hex(actual.rgba)))
            for row,strip in zip(expected_rows,expected['strips']):
                indices=[row*4+i+offset for i in range(4)for offset in (0,4)]
                if len(strip)!=8:raise ValueError(('Original strip extent',case))
                for index,v in zip(indices,strip):
                    if v['rgba']!=actual.rgba or not same(v['position'],actual.positions[index]) or not same(v['uv'],actual.uv[index]):
                        raise ValueError(('Strip submission mismatch',case,row,index))
            if actual.queries!=expected['queries']:raise ValueError(('Query count mismatch',case,actual.queries,expected['queries']))
            cases+=1;strips+=len(expected['strips']);queries+=actual.queries;miss_rows+=sum(actual.rejected)
        report=dict(dol_sha256=DOL_SHA256,cases=cases,original_strips=strips,ground_queries=queries,rejected_vertices=miss_rows,
            original_matrix_binding_cases=matrix_cases,original_default_scale_initializer=True,
            numeric_mismatches=0,source_functions=['DrawAmbientShadow802CFE08..802D075C','FindClosestFace80308560','HeightAtPoint80308DA0'],
            boundaries=['Explicit original CarRenderInfo bounds/matrices/owner state and collider triangle lists',
                'Renderer texture-strip submission captured; actual GPU state/pixels remain separate',
                'Fixture geometry exercises numeric producer; not a whole-game playthrough'])
        a.output.write_text(json.dumps(report,indent=2)+'\n');return report

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--dol',type=Path,required=True)
    p.add_argument('--dolphin',type=Path,required=True);p.add_argument('--output',type=Path,required=True)
    p.add_argument('--cases',type=int,default=128);print(json.dumps(verify(p.parse_args()),indent=2))
