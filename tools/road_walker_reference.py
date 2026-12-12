#!/usr/bin/env python3
"""Original road_walker sort/traversal/scoring from projected source candidates."""
import argparse,ctypes as C,json,random,struct,subprocess,tempfile
from pathlib import Path
from vehicle_ai_roads_reference import Reference as OwnerReference,Spot
from road_nav_route_reference import Network,Nav,World,Vector,ROOT
from road_nav_cookie_reference import Cookies
from vehicle_race_ai_seek_reference import State as SeekState,Input as SeekInput
from vehicle_dolphin_frsqrte import DolphinFrsqrteReference
from vehicle_ppc_reference import DOL_SHA256
from road_grid_reference import Grid
from vehicle_ai_navigation_reference import Reference as SeekReference
class Start(C.Structure):_fields_=[('cost',C.c_float),('spot',Spot),('position',Vector)]
class Walker(C.Structure):_fields_=[('network',C.POINTER(Network)),('grid',C.POINTER(Grid)),('seen',C.c_void_p),('seen_bytes',C.c_size_t),('starts',C.POINTER(Start)),('capacity',C.c_size_t),('workspace',C.c_void_p),('workspace_bytes',C.c_size_t)]
def encoded_spot(s):return struct.pack('>hI2f',s.segment,s.direction,s.parameter,s.lane_offset)
class Reference(OwnerReference):
    WALKER=0x60100000
    STARTS=0x60101000
    def __init__(self,*args):
        super().__init__(*args);self.u.mem_map(0x60030000,0xd0000);self.u.mem_map(0x60100000,0x10000)
        self.extra_allowed+=((0x800206f8,0x80021a28),(0x8003d9a0,0x8003e850))
        self.full=False
    def _hook(self,u,pc,size,user):
        if self.full:
            if pc in (0x8005c414,0x8005c3a0):
                if pc==0x8005c414:u.reg_write(self.reg.UC_PPC_REG_3,0)
                else:self.putfloating(1,0)
                u.reg_write(self.reg.UC_PPC_REG_PC,u.reg_read(self.reg.UC_PPC_REG_LR));return
            if pc==0x800206f8:return SeekReference._hook(self,u,pc,size,user)
        return super()._hook(u,pc,size,user)
    def install_grid(self,data):
        self.u.mem_map(0x60200000,0x80000);self.u.mem_map(0x60300000,0x80000)
        self.u.mem_write(0x60300000,data);self.u.mem_write(0x60200000,data[64:96]+struct.pack('>I',0x60201000))
        rows,columns=struct.unpack_from('>2I',data,88);count=rows*columns
        table=b''.join(struct.pack('>I',0x60300000+at if at else 0)for at in struct.unpack_from('<'+str(count)+'I',data,128))
        self.u.mem_write(0x60201000,table);self.u.mem_write(0x80438f74,struct.pack('>I',0x60200000))
        self.u.mem_write(0x804ffef8,struct.pack('>I',len(self.segments)//22))
        self.u.mem_write(0x804aa704,struct.pack('>I',1));self.u.mem_write(0x804aa700,struct.pack('>I',0x60270000));self.u.mem_write(0x60270000,struct.pack('>I',0x60270000))
        self.extra_allowed+=((0x80000000,0x80400000),)
    def whole(self,position,direction,near,far,racing):
        si=SeekInput();si.source_clock=1
        self.priming=True;self.seek(SeekState(1,Vector(0,0,0)),si,Nav(),World(False,False,123,None,None));self.priming=False
        u=self.u;r=self.reg;u.mem_write(self.WALKER,struct.pack('>I',int(racing))+bytes(156))
        u.mem_write(0x60103000,struct.pack('>3f',*position));u.mem_write(0x60103020,struct.pack('>3f',*direction))
        u.mem_write(0x60270000,struct.pack('>I',0x60270000))
        u.mem_write(0x7000e000,bytes(8192));self.allocation=0x60050000;self.pair1={};self.instructions=0
        for reg,value in ((r.UC_PPC_REG_1,0x7000ff00),(r.UC_PPC_REG_3,self.WALKER),(r.UC_PPC_REG_4,0x60103000),(r.UC_PPC_REG_5,0x60103020),(r.UC_PPC_REG_6,0xffffffff),(r.UC_PPC_REG_7,0xffffffff),(r.UC_PPC_REG_LR,0x6000fff0)):u.reg_write(reg,value)
        self.putfloating(1,near);self.putfloating(2,far);self.full=True
        try:u.emu_start(0x800206f8,0x6000fff0,count=6000000,timeout=20000000)
        finally:self.full=False
        if u.reg_read(r.UC_PPC_REG_PC)!=0x6000fff0:raise ValueError(('Original fullwalker budget exceeded',hex(u.reg_read(r.UC_PPC_REG_PC)),self.instructions))
        found=bool(u.reg_read(r.UC_PPC_REG_3));state=bytes(u.mem_read(self.WALKER,160))
        return found,[struct.pack('>hI2f',*struct.unpack_from('>h2xI2f',state,8+i*16))for i in range(3)]
    def candidates(self,starts,position,direction,near,far,racing):
        si=SeekInput();si.source_clock=1
        self.priming=True;self.seek(SeekState(1,Vector(0,0,0)),si,Nav(),World(False,False,123,None,None));self.priming=False
        u=self.u;r=self.reg;raw=bytearray(160);struct.pack_into('>I',raw,0,int(racing))
        struct.pack_into('>3f',raw,0x38,*direction)
        struct.pack_into('>3f',raw,0x44,*[position[i]+direction[i]*near for i in range(3)])
        struct.pack_into('>3f',raw,0x50,*[position[i]+direction[i]*far for i in range(3)])
        struct.pack_into('>2h',raw,0x5c,-1,-1);struct.pack_into('>f',raw,0x60,near/far)
        u.mem_write(self.WALKER,bytes(raw));encoded=b''.join(struct.pack('>fh2xI2f3f',s.cost,s.spot.segment,s.spot.direction,s.spot.parameter,s.spot.lane_offset,*s.position)for s in starts)
        u.mem_write(self.STARTS,encoded);u.mem_write(0x7000e000,bytes(8192));self.allocation=0x60010000;self.pair1={};self.instructions=0
        u.mem_write(0x7000f030,struct.pack('>II',self.STARTS,self.STARTS+len(encoded)))
        for reg,value in ((r.UC_PPC_REG_1,0x7000f000),(r.UC_PPC_REG_3,self.STARTS),(r.UC_PPC_REG_4,self.STARTS+len(encoded)),(r.UC_PPC_REG_28,self.WALKER)):u.reg_write(reg,value)
        self.putfloating(28,near);self.putfloating(29,far)
        try:u.emu_start(0x80021070,0x80021134,count=6000000,timeout=5000000)
        except Exception as e:raise RuntimeError(('source fragment failed',hex(u.reg_read(r.UC_PPC_REG_PC)),self.allocation))from e
        if u.reg_read(r.UC_PPC_REG_PC)!=0x80021134:raise ValueError('Original walker fragment budget exceeded')
        state=bytes(u.mem_read(self.WALKER,160));score=struct.unpack_from('>f',state,4)[0]
        found=score<3.4028234663852886e38
        spots=[struct.pack('>hI2f',*struct.unpack_from('>h2xI2f',state,8+i*16))for i in range(3)]
        order=[struct.unpack('>h',u.mem_read(self.STARTS+i*32+4,2))[0]for i in range(len(starts))]
        return found,spots,order,struct.unpack_from('>2I',state,0x94)
def verify(a):
    raw=a.network.read_bytes();counts=struct.unpack_from('<4I',raw,16);offsets=struct.unpack_from('<4I',raw,32)
    segments=raw[offsets[1]:offsets[1]+counts[1]*22];records=raw[offsets[3]:offsets[3]+counts[3]*8]
    coverage=dict(found=0,not_found=0,sort_partition=0,walks=0,ends=0,full_calls=0,full_found=0)
    with tempfile.TemporaryDirectory() as td,DolphinFrsqrteReference(a.dolphin) as sqrt:
        so=Path(td)/'walker.so';subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-fno-fast-math','-ffp-contract=off','-shared','-fPIC','-I'+str(ROOT/'include'),
            *[str(ROOT/'source_bmw'/n) for n in ('mw_original_road_walker.c','mw_original_road_grid.c','mw_original_road_projection.c','mw_original_ai_roads.c','mw_original_ai_navigation.c','mw_original_road_nav.c','mw_original_race_ai.c','mw_ai_adaptive_pid.c','mw_gekko_math.c')],'-lm','-o',str(so)],check=True)
        lib=C.CDLL(str(so));load=lib.mw_original_road_network_open;load.argtypes=[C.POINTER(Network),C.c_void_p,C.c_size_t];load.restype=C.c_bool
        buffer=C.create_string_buffer(raw);network=Network();assert load(C.byref(network),buffer,len(raw))
        init=lib.mw_original_ai_path_spot_init;init.argtypes=[C.POINTER(Network),C.POINTER(Spot),C.POINTER(Nav),C.POINTER(Cookies)];init.restype=C.c_bool
        construct=lib.mw_original_road_construct;construct.argtypes=[C.POINTER(Nav),C.POINTER(Cookies)];construct.restype=C.c_bool
        fn=lib.mw_original_road_walk_candidates;fn.argtypes=[C.POINTER(Network),C.POINTER(Start),C.c_size_t,C.POINTER(C.c_float),C.POINTER(C.c_float),C.c_float,C.c_float,C.c_int16,C.c_int16,C.c_bool,C.POINTER(Spot),C.POINTER(C.c_bool)];fn.restype=C.c_bool
        ref=Reference(a.dol.read_bytes(),sqrt,a.roads.read_bytes(),segments,records);rng=random.Random(0x206f8)
        if a.grid:
            grid_data=a.grid.read_bytes();grid_raw=C.create_string_buffer(grid_data);grid=Grid()
            lib.mw_original_road_grid_open.argtypes=[C.POINTER(Grid),C.c_void_p,C.c_size_t];lib.mw_original_road_grid_open.restype=C.c_bool
            assert lib.mw_original_road_grid_open(C.byref(grid),grid_raw,len(grid_data))
            lib.mw_original_road_walker_workspace_bytes.restype=C.c_size_t
            workspace=C.create_string_buffer(lib.mw_original_road_walker_workspace_bytes())
            seen=C.create_string_buffer((network.segment_count+7)//8);scratch=(Start*network.segment_count)();walker=Walker(C.pointer(network),C.pointer(grid),C.cast(seen,C.c_void_p),C.sizeof(seen),scratch,network.segment_count,C.cast(workspace,C.c_void_p),C.sizeof(workspace))
            full=lib.mw_original_road_walk;full.argtypes=[C.c_void_p,C.POINTER(C.c_float),C.POINTER(C.c_float),C.c_float,C.c_float,C.c_int16,C.c_int16,C.c_bool,C.POINTER(Spot),C.POINTER(C.c_bool)];full.restype=C.c_bool
        for i in range(a.cases):
            count=1 if i%3==0 else (3,17,32,65)[i%4];starts=(Start*count)()
            for j in range(count):
                spot=Spot((i*127+j*17)%counts[1],(i+j)%2,rng.random(),rng.uniform(-5,5));nav=Nav();cookies=Cookies()
                assert construct(C.byref(nav),C.byref(cookies)) and init(C.byref(network),C.byref(spot),C.byref(nav),C.byref(cookies)),(i,j,spot.segment)
                starts[j]=Start(rng.randrange(5) if i%5==0 else rng.uniform(0,30),spot,nav.geometry.position[0])
            direction=Vector(0,0,1);position=Vector(*starts[0].position);near=C.c_float(rng.uniform(2,35)).value;far=C.c_float(rng.uniform(90,180)).value
            expected,spots,order,counters=ref.candidates(starts,position,direction,near,far,bool(i%2))
            out=(Spot*3)();found=C.c_bool()
            if not fn(C.byref(network),starts,count,position,direction,near,far,-1,-1,bool(i%2),out,C.byref(found)):raise AssertionError((i,'native rejected'))
            actual_order=[s.spot.segment for s in starts]
            if actual_order!=order:raise AssertionError((i,'sort mismatch',actual_order,order))
            if found.value!=expected or (expected and [encoded_spot(s)for s in out]!=spots):raise AssertionError((i,'walker mismatch',found.value,expected,[encoded_spot(s).hex()for s in out],[s.hex()for s in spots]))
            coverage['found' if expected else 'not_found']+=1;coverage['sort_partition']+=count>16;coverage['walks']+=counters[0];coverage['ends']+=counters[1]
            if a.grid:
                # The full source call owns cached spline/global-list lifetime.
                # Isolate that original manager state from preceding fragments
                # and from artificial allocator-address reuse across calls.
                full_ref=Reference(a.dol.read_bytes(),sqrt,a.roads.read_bytes(),segments,records);full_ref.install_grid(grid_data)
                expected,spots=full_ref.whole(position,direction,near,far,bool(i%2));found.value=False
                assert full(C.byref(walker),position,direction,near,far,-1,-1,bool(i%2),out,C.byref(found)),(i,'full native rejected')
                if found.value!=expected or (expected and [encoded_spot(s)for s in out]!=spots):raise AssertionError((i,'full walker mismatch',found.value,expected,[encoded_spot(s).hex()for s in out],[s.hex()for s in spots]))
                coverage['full_calls']+=1;coverage['full_found']+=expected
        report=dict(source_dol_sha256=DOL_SHA256,original_sort_traversal_scoring_calls=a.cases,mismatches=0,coverage=coverage,
            limits=['Fragment comparison supplies projected records; original sort, graph traversal, target initialization and scoring execute unchanged',
                    'Optional full calls also execute original grid lookup, candidate projection, set deduplication and selection; allocator/spline memory and profiler clock are explicit boundaries',
                    'No main opponent activation, avoidance/strategy or full original trajectory claim'])
        a.output.write_text(json.dumps(report,indent=2)+'\n');return report
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for n in ('dol','dolphin','roads','network','output'):p.add_argument('--'+n,type=Path,required=True)
    p.add_argument('--grid',type=Path,help='Also execute entire original walk_road with unchanged original grid')
    p.add_argument('--cases',type=int,default=128);a=p.parse_args();print(json.dumps(verify(a),indent=2))
