#!/usr/bin/env python3
"""Original seek with real original constructor/clone/road advance, not a fitted point."""
import argparse,ctypes as C,json,random,struct,subprocess,tempfile
from pathlib import Path
from road_nav_clone_reference import Reference as RoadReference
from road_nav_route_reference import Network,Nav,World,Vector,ROOT
from vehicle_race_ai_seek_reference import State,Input
from vehicle_dolphin_frsqrte import DolphinFrsqrteReference
from vehicle_ppc_reference import DOL_SHA256

Update=C.CFUNCTYPE(C.c_bool,C.c_void_p,C.POINTER(Network),C.POINTER(Nav))
WorldUpdate=C.CFUNCTYPE(C.c_bool,C.c_void_p,C.POINTER(Network),C.POINTER(Nav),C.POINTER(World))
class Reference(RoadReference):
    AI=0x6000c000
    CURRENT=0x60007000
    def __init__(self,raw,sqrt,roads,segments,records):
        super().__init__(raw,sqrt,roads,segments,records)
        self.extra_allowed+=((0x800221ac,0x80022448),(0x802fac8c,0x802fae5c),
            (0x802faf00,0x802fb11c),(0x80193c80,0x80193d80),
            (0x8030279c,0x803028ec),(0x801933d8,0x80193458),(0x80193d80,0x80193e04),(0x80198b28,0x80198ba4))
    def _hook(self,u,pc,size,data):
        r=self.reg;x=getattr(self,'input',None)
        def result(value=None):
            if value is not None:u.reg_write(r.UC_PPC_REG_3,value)
            u.reg_write(r.UC_PPC_REG_PC,u.reg_read(r.UC_PPC_REG_LR))
        if pc==0x80192a0c:
            at=self.allocation;self.allocation+=0x1000
            assert u.reg_read(r.UC_PPC_REG_4)<=0x1000
            u.mem_write(at,bytes(0x1000));result(at);return
        if pc==0x80192acc:result();return
        if pc==0x80021a28:self.updates+=1;result();return
        if pc==0x802782fc:self.putfloating(1,x.source_clock);result();return
        if pc==0x8019480c:result(0x6000d000);return
        if 0x6000f100<=pc<=0x6000f140:
            slot=(pc-0x6000f100)//16
            if slot==0:result(int(x.perpetrator_is_racing))
            elif slot==1:result(self.CURRENT)
            elif slot==2:result(0x6000d200)
            elif slot==3:result(int(x.pursuit_is_jerk))
            else:
                u.mem_write(u.reg_read(r.UC_PPC_REG_4),struct.pack('>3f',*x.world_velocity));result()
            return
        return super()._hook(u,pc,size,data)
    def seek(self,state,x,current,world):
        self.input=x;self.updates=0;self.transitions=0;self.cookie_steps=0;self.pair1={};self.instructions=0;self.allocation=0x60010000
        u=self.u;r=self.reg;owner=bytearray(1876)
        struct.pack_into('>I',owner,0x38,0x6000cf00);struct.pack_into('>I',owner,0x54,0x6000d100)
        struct.pack_into('>I',owner,0xc4,0x6000d300 if x.pursuit_present else 0)
        struct.pack_into('>f3f',owner,0x11c,state.last_update,*state.position)
        struct.pack_into('>h',owner,0x1e2,current.route.segment);u.mem_write(self.AI,bytes(owner))
        raw=bytearray(752);struct.pack_into('>I',raw,0x4c,int(current.route.valid))
        raw[0x98]=current.route.node_index;struct.pack_into('>Hf',raw,0x9a,current.route.segment,current.geometry.parameter)
        raw[0x2c1]=current.lane_index;struct.pack_into('>f',raw,0x2c4,current.geometry.lane_offset);u.mem_write(self.CURRENT,bytes(raw))
        u.mem_write(0x6000cf00,bytes(4))
        for obj,vt in ((0x6000d000,0x6000d400),(0x6000d200,0x6000d500),(0x6000d300,0x6000d600)):
            u.mem_write(obj,struct.pack('>II',0,vt))
        for table,off,slot in ((0x6000d400,0x50,0),(0x6000d100,0x170,1),(0x6000d100,0x10,2),(0x6000d600,0x250,3),(0x6000d500,0xd8,4)):
            u.mem_write(table+off,struct.pack('>h2xI',0,0x6000f100+slot*16))
        u.mem_write(0x80438fd4,struct.pack('>I',0x61120000));u.mem_write(0x80438fdc,struct.pack('>I',0x61150000))
        u.mem_write(0x80438fc8,struct.pack('>I',0x60008000));u.mem_write(0x8041d30c,struct.pack('>I',0x60008000));u.mem_write(0x60009aac,bytes(4))
        u.mem_write(0x8043901c,struct.pack('>I',int(world.random_direction_enabled)))
        u.mem_write(0x80415958,struct.pack('>I',world.random_seed));u.mem_write(0x804ffef4,struct.pack('>I',int(x.source_racer_filter_enabled)))
        u.mem_write(0x7000f000,bytes(4096))
        for reg,value in ((r.UC_PPC_REG_1,0x7000ff00),(r.UC_PPC_REG_3,self.AI),(r.UC_PPC_REG_LR,0x6000fff0)):u.reg_write(reg,value)
        u.emu_start(0x800221ac,0x6000fff0,count=3000000,timeout=3000000)
        if u.reg_read(r.UC_PPC_REG_PC)!=0x6000fff0:raise ValueError('Seek/navigation source budget exceeded')
        return bytes(u.mem_read(self.AI+0x11c,16)),struct.unpack('>I',u.mem_read(0x80415958,4))[0]

def verify(a):
    raw=a.network.read_bytes();counts=struct.unpack_from('<4I',raw,16);offsets=struct.unpack_from('<4I',raw,32)
    segments=raw[offsets[1]:offsets[1]+counts[1]*22];records=raw[offsets[3]:offsets[3]+counts[3]*8]
    coverage=dict(cached=0,invalid=0,refreshed=0,segment_transitions=0,updated_segment=0,rollback=0)
    with tempfile.TemporaryDirectory() as td,DolphinFrsqrteReference(a.dolphin) as sqrt:
        so=Path(td)/'seek.so'
        subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-fno-fast-math','-ffp-contract=off','-shared','-fPIC','-I'+str(ROOT/'include'),
            *[str(ROOT/'source_bmw'/n) for n in ('mw_original_ai_navigation.c','mw_original_road_nav.c','mw_original_race_ai.c','mw_ai_adaptive_pid.c','mw_gekko_math.c')],'-lm','-o',str(so)],check=True)
        lib=C.CDLL(str(so));load=lib.mw_original_road_network_open;load.argtypes=[C.POINTER(Network),C.c_void_p,C.c_size_t];load.restype=C.c_bool
        buffer=C.create_string_buffer(raw);network=Network();assert load(C.byref(network),buffer,len(raw))
        entry=lib.mw_original_ai_navigation_seek_world_work;entry.argtypes=[C.POINTER(Network),C.POINTER(Nav),C.POINTER(World),C.POINTER(State),C.POINTER(Input),WorldUpdate,C.c_void_p,C.POINTER(C.c_bool),C.c_void_p,C.c_size_t];entry.restype=C.c_bool
        size_fn=lib.mw_original_ai_navigation_workspace_bytes;size_fn.restype=C.c_size_t
        align_fn=lib.mw_original_ai_navigation_workspace_alignment;align_fn.restype=C.c_size_t
        size=size_fn();alignment=align_fn();workspace=C.create_string_buffer(size+alignment-1);at=(C.addressof(workspace)+alignment-1)//alignment*alignment
        def fn(*args):return entry(*args,at,size)
        ref=Reference(a.dol.read_bytes(),sqrt,a.roads.read_bytes(),segments,records);rng=random.Random(0x221ac12)
        for i in range(a.cases):
            current=Nav();current.route.segment=(i*127)%counts[1];current.route.node_index=i%2;current.route.valid=i%19!=0
            current.geometry.parameter=rng.random();current.geometry.lane_offset=rng.uniform(-8,8);current.lane_index=i%15
            updated=Nav.from_buffer_copy(bytes(current));updated.route.segment=(current.route.segment+1)%counts[1]
            state=State();state.last_update=1;state.position[:]=[1,2,3]
            x=Input();x.source_clock=1.1 if i%7==0 else 2;x.world_velocity[:]=[rng.uniform(-40,40),rng.uniform(-2,2),rng.uniform(-40,40)]
            x.current_segment_flags=0xffff;x.perpetrator_is_racing=i%3!=0;x.source_racer_filter_enabled=i%2!=0;x.pursuit_present=i%5==0;x.pursuit_is_jerk=i%10==0
            world=World(bool(i%2),False,rng.randrange(2**32),None,None);expected,seed=ref.seek(state,x,updated,world);calls=[]
            @WorldUpdate
            def update(_,n,nav,world):calls.append(1);C.memmove(nav,C.byref(updated),C.sizeof(Nav));return True
            changed=C.c_bool(False)
            assert fn(C.byref(network),C.byref(current),C.byref(world),C.byref(state),C.byref(x),update,None,C.byref(changed)),('rejected',i)
            actual=struct.pack('>f3f',state.last_update,*state.position)
            if actual!=expected or world.random_seed!=seed:raise AssertionError((i,actual.hex(),expected.hex(),world.random_seed,seed))
            assert calls==[1] and bytes(current)==bytes(updated) and ref.updates==1
            coverage['segment_transitions']+=ref.transitions;coverage['updated_segment']+=1
            coverage['cached' if x.source_clock<1.33 else 'refreshed' if updated.route.valid else 'invalid']+=1
            saved=(bytes(current),bytes(world),bytes(state));changed.value=True
            @WorldUpdate
            def fail(_,n,nav,world):nav.contents.route.segment=65535;return True
            assert not fn(C.byref(network),C.byref(current),C.byref(world),C.byref(state),C.byref(x),fail,None,C.byref(changed))
            assert saved==(bytes(current),bytes(world),bytes(state)) and changed.value;coverage['rollback']+=1
        report=dict(source_dol_sha256=DOL_SHA256,native_entry='caller-owned workspace',host_workspace_bytes=size,complete_original_seek_with_constructor_clone_advance=a.cases,
            float_bit_cache_or_rng_mismatches=0,coverage=coverage,limits=[
                'Actual UpdateRoads/current-road acquisition remains supplied owner boundary; it is called even on cached ticks',
                'Spline allocation/free are explicit reference memory boundaries; no source numeric or route result is supplied',
                'Original seek, constructor, clone, route choice and road advance execute unchanged on original network',
                'No main opponent activation, task/strategy, occlusion or original full-trajectory claim'])
        a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_text(json.dumps(report,indent=2)+'\n');return report
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for n in ('dol','dolphin','roads','network','output'):p.add_argument('--'+n,type=Path,required=True)
    p.add_argument('--cases',type=int,default=512);a=p.parse_args();print(json.dumps(verify(a),indent=2))
