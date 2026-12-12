#!/usr/bin/env python3
"""Whole original DrawKeithProjShadow numeric geometry/terrain/strip oracle."""
import argparse
import ctypes as C
import json
import math
from pathlib import Path
import random
import struct
import subprocess
import tempfile
from ambient_shadow_reference import Reference as AmbientReference,Face,State,Sun,Terrain,Ground,position_bytes,face_bytes
from vehicle_dolphin_frsqrte import DolphinFrsqrteReference
from vehicle_ppc_reference import DOL_SHA256
ROOT=Path(__file__).resolve().parents[1]
class Profile(C.Structure):_fields_=[('points',(C.c_float*4)*16),('dimensions',C.c_float*3),('sin',C.c_float),('cos',C.c_float),('atan',C.c_uint16*257)]
class Vertex(C.Structure):_fields_=[('position',C.c_float*3),('uv',C.c_float*2)]
class Strip(C.Structure):_fields_=[('first',C.c_uint16),('count',C.c_uint16)]
class Geometry(C.Structure):_fields_=[('vertices',Vertex*204),('strips',Strip*28),('rgba',C.c_uint32),('vertex_count',C.c_uint32),('strip_count',C.c_uint32),('hull_count',C.c_uint32),('queries',C.c_uint32)]
class Input(C.Structure):_fields_=[('profile',C.POINTER(Profile)),('sun',C.POINTER(Sun)),('position',C.c_float*3),('model',C.c_float*16),('elevation',C.c_float),('flow',C.c_uint32),('car_type',C.c_uint32),('usage',C.c_uint32),('lod',C.c_int32),('part_lod',C.c_int32),('enabled',C.c_bool),('texture',C.c_bool)]
def bits(v):return struct.pack('>'+str(len(v))+'f',*v)
class Reference(AmbientReference):
    def __init__(self,*args):
        super().__init__(*args)
        self.extra_allowed+=((0x802cecd4,0x802cfdbc),(0x8005cf50,0x8005d338),(0x80313d08,0x80314694),(0x80060d50,0x80060d98))
        self.keith=False
    def _hook(self,u,pc,size,user):
        if self.keith:
            r=self.reg
            if pc==0x80308044:self.queries+=1
            if pc in(0x8010e61c,0x8010e928):
                self.strips.append(dict(count=u.reg_read(r.UC_PPC_REG_4),positions=[],colors=[],uv=[]))
                u.reg_write(r.UC_PPC_REG_3,1)
            elif pc in(0x8010e884,0x8010e908):self.strips[-1]['positions'].append(struct.unpack('>3f',u.mem_read(u.reg_read(r.UC_PPC_REG_3),12)))
            elif pc in(0x8010e808,0x8010e8c8):self.strips[-1]['colors'].append(u.reg_read(r.UC_PPC_REG_3))
            elif pc in(0x8010e854,0x8010e8e8):self.strips[-1]['uv'].append((self.floating(1),self.floating(2)))
            elif pc in(0x8010e698,0x8010e948):
                s=self.strips[-1];assert s['count']==len(s['positions'])==len(s['colors'])==len(s['uv'])
            else:return super()._hook(u,pc,size,user)
            u.reg_write(r.UC_PPC_REG_PC,u.reg_read(r.UC_PPC_REG_LR));return
        return super()._hook(u,pc,size,user)
    def projected(self,state,inp,faces):
        self._triangles(b''.join(face_bytes(f)for f in faces));u=self.u;r=self.reg;cri=self.CRI
        u.mem_write(cri,bytes(0x1800));u.mem_write(cri+0x38,struct.pack('>I',0x60002000));u.mem_write(cri+0x3c,position_bytes(state.world))
        u.mem_write(cri+0xc8,struct.pack('>I',0x60008200));u.mem_write(cri+0x1610,struct.pack('>I',inp.part_lod))
        u.mem_write(0x8047ff04,struct.pack('>I',inp.flow));u.mem_write(0x80437600,struct.pack('>f',inp.elevation));u.mem_write(0x80437608,struct.pack('>I',int(inp.enabled)))
        u.mem_write(0x804a676c,struct.pack('>3f',*inp.position));u.mem_write(0x804a677c,struct.pack('>3f',*state.plane))
        u.mem_write(0x8041ab8c,struct.pack('>I',0x60008000 if inp.sun else 0))
        if inp.sun:u.mem_write(0x60008000,bytes(32)+struct.pack('>6f',*inp.sun.contents.position,*inp.sun.contents.shadow))
        u.mem_write(self.MATRIX,struct.pack('>16f',*inp.model));u.mem_write(self.POINT,struct.pack('>3f',*inp.position))
        self.strips=[];self.queries=0;self.instructions=0;self.pair1={};self.keith=True
        try:self._run(0x802cf720,0x6000fff0,[(r.UC_PPC_REG_1,0x7000f000),(r.UC_PPC_REG_3,cri),(r.UC_PPC_REG_4,0x60008500),
            (r.UC_PPC_REG_5,self.POINT),(r.UC_PPC_REG_6,self.MATRIX),(r.UC_PPC_REG_7,self.MATRIX),(r.UC_PPC_REG_8,self.MATRIX),(r.UC_PPC_REG_9,inp.lod),(r.UC_PPC_REG_LR,0x6000fff0)])
        finally:self.keith=False
        return dict(strips=self.strips,queries=self.queries,world=bytes(u.mem_read(cri+0x3c,60)),
            light=list(struct.unpack('>3f',u.mem_read(0x804a6c8c,12))))
def verify(a):
    with tempfile.TemporaryDirectory()as td,DolphinFrsqrteReference(a.dolphin)as estimate:
        so=Path(td)/'projected.so'
        sources=('mw_original_projected_shadow.c','mw_original_ambient_shadow.c','mw_original_sun.c','mw_gekko_math.c','mw_nis_director.c','mw_nis.c')
        subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-ffp-contract=off','-shared','-fPIC','-I'+str(ROOT/'include'),*[str(ROOT/'source_bmw'/f)for f in sources],'-lm','-o',str(so)],check=True)
        lib=C.CDLL(str(so));lib.mw_original_projected_shadow_profile_open.argtypes=[C.POINTER(Profile),C.c_void_p,C.c_size_t];lib.mw_original_projected_shadow_profile_open.restype=C.c_bool
        lib.mw_original_projected_shadow_produce.argtypes=[C.POINTER(State),C.POINTER(Input),Ground,C.c_void_p,C.POINTER(Geometry)];lib.mw_original_projected_shadow_produce.restype=C.c_bool
        profile=Profile();raw=a.profile.read_bytes();assert lib.mw_original_projected_shadow_profile_open(C.byref(profile),raw,len(raw))
        ground=Ground(('mw_original_ambient_shadow_collider_ground',lib));ref=Reference(a.dol.read_bytes(),estimate);rng=random.Random(0x802cf720)
        fixtures=[];strips=0;vertices=0;queries=0
        for case in range(a.cases):
            inp=Input();inp.profile=C.pointer(profile);inp.flow=6;inp.car_type=68;inp.usage=0;inp.lod=case%3;inp.part_lod=0 if case%4 else inp.lod;inp.enabled=True;inp.texture=True
            inp.position[:]=[rng.uniform(-20,20),rng.uniform(-20,20),.25+(case%10)*.75]
            yaw=case*.17;c=math.cos(yaw);s=math.sin(yaw);tilt=(case%7-3)*.07;p=math.cos(tilt);q=math.sin(tilt)
            inp.model[:]=[c,s,0,0,-s*p,c*p,q,0,s*q,-c*q,p,0,*inp.position,1]
            sun=Sun();sun.shadow[:]=([5300,-3550,3000]if case%5 else[4500,-300,1700]);sun.position[:]=sun.shadow;inp.sun=C.pointer(sun)
            if case%13==12:sun.shadow[:]=[10000,5000,100] # actual low-elevation clamp
            state=State();state.world.offset=1.25;state.plane[:]=[0,0,1];inp.elevation=min(max(inp.position[2]*.125,0),1)
            faces=(Face*2)();slope=(case%5-2)*.025
            for f,verts in zip(faces,[((-100,-100),(-100,100),(100,-100)),((100,-100),(-100,100),(100,100))]):
                for field,(x,z)in zip(('point0','point1','point2'),verts):getattr(f,field)[:]=[x,slope*x,z]
                f.surface=0x12345678;f.attributes=4
            state.plane[:]=[0,slope,1];terrain=Terrain(faces,0 if case%17==16 else 2)
            native=State.from_buffer_copy(state);actual=Geometry()
            assert lib.mw_original_projected_shadow_produce(C.byref(native),C.byref(inp),ground,C.byref(terrain),C.byref(actual))
            expected=ref.projected(state,inp,faces[:terrain.count])
            if actual.strip_count!=len(expected['strips']):raise ValueError(('strip count',case,actual.strip_count,len(expected['strips']),actual.hull_count,expected['light']))
            for i,spec in enumerate(expected['strips']):
                entry=actual.strips[i]
                if entry.count!=spec['count']:raise ValueError(('strip extent',case,i,entry.count,spec['count']))
                for j,(pos,uv,color)in enumerate(zip(spec['positions'],spec['uv'],spec['colors'])):
                    v=actual.vertices[entry.first+j]
                    if bits(v.position)!=bits(pos):raise ValueError(('position',case,i,j,list(v.position),pos,expected['light']))
                    if bits(v.uv)!=bits(uv):raise ValueError(('uv',case,i,j,list(v.uv),uv))
                    if actual.rgba!=color:raise ValueError(('color',case,hex(actual.rgba),hex(color)))
            if actual.queries!=expected['queries']:raise ValueError(('queries',case,actual.queries,expected['queries']))
            if position_bytes(native.world)!=expected['world']:raise ValueError(('world state',case,position_bytes(native.world).hex(),expected['world'].hex()))
            strips+=actual.strip_count;vertices+=actual.vertex_count;queries+=actual.queries
            fixtures.append(dict(input=list(bytes(inp)),state=list(bytes(state)),geometry=list(bytes(actual))))
        report=dict(dol_sha256=DOL_SHA256,cases=a.cases,matched=True,strips=strips,vertices=vertices,ground_queries=queries,
            scope='Whole DrawKeithProjShadow including sh_Setup, original qsort/ch2d, convex terrain sampling, smoothing and typed renderer submissions',
            limits=['Authored input boundaries, not complete caller/owner or original-gameplay recording','Original paired arithmetic reference semantics documented in map_recovery_contact_reference','PICA state/final pixels separate'],fixtures=fixtures)
        a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_text(json.dumps(report,separators=(',',':'))+'\n')
        print(json.dumps({k:report[k]for k in('cases','matched','strips','vertices','ground_queries')}))
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--dol',type=Path,required=True);p.add_argument('--dolphin',type=Path,required=True);p.add_argument('--profile',type=Path,required=True);p.add_argument('--output',type=Path,required=True);p.add_argument('--cases',type=int,default=128)
    verify(p.parse_args())
