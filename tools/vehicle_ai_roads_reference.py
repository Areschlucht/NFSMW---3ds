#!/usr/bin/env python3
"""Whole original UpdateRoads, including actual path_spot/nav numerical consumers."""
import argparse,ctypes as C,json,random,struct,subprocess,tempfile
from pathlib import Path
from vehicle_ai_navigation_reference import Reference as SeekReference
from road_nav_clone_reference import Reference as RoadReference
from road_nav_route_reference import Network,Nav,World,Vector,ROOT
from road_nav_cookie_reference import Cookies
from vehicle_dolphin_frsqrte import DolphinFrsqrteReference
from vehicle_ppc_reference import DOL_SHA256

class Spot(C.Structure):_fields_=[('segment',C.c_int16),('direction',C.c_uint32),('parameter',C.c_float),('lane_offset',C.c_float)]
class State(C.Structure):_fields_=[('current',Nav),('future',Nav),('current_cookies',Cookies),('future_cookies',Cookies),('last_full_update',C.c_float),('last_update',C.c_float),('far_position',Vector),('far_direction',Vector),('previous_segment',C.c_int16),('previous_node',C.c_int16)]
class Input(C.Structure):_fields_=[('source_clock',C.c_float),('position',Vector),('world_velocity',Vector),('forward',Vector),('perpetrator_is_racing',C.c_bool),('source_racer_filter_enabled',C.c_bool)]
Walk=C.CFUNCTYPE(C.c_bool,C.c_void_p,C.POINTER(C.c_float),C.POINTER(C.c_float),C.c_float,C.c_float,C.c_int16,C.c_int16,C.c_bool,C.POINTER(Spot),C.POINTER(C.c_bool))
class Reference(SeekReference):
    def __init__(self,*args):
        super().__init__(*args);self.extra_allowed+=((0x80021a28,0x800220ec),(0x80020438,0x800206f8),(0x80301b6c,0x80301d8c),(0x802fb97c,0x802fb9ac),(0x803013e0,0x8030183c))
    def _hook(self,u,pc,size,data):
        r=self.reg
        def result(value=None):
            if value is not None:u.reg_write(r.UC_PPC_REG_3,value)
            u.reg_write(r.UC_PPC_REG_PC,u.reg_read(r.UC_PPC_REG_LR))
        if pc==0x80021d24:self.current_advances+=1
        if pc==0x80021eb4:self.future_advances+=1
        if pc==0x80021a28 and not getattr(self,'priming',False):return RoadReference._hook(self,u,pc,size,data)
        if pc==0x6000f110 and getattr(self,'combined',False):result(self.AI+0x148);return
        if pc==0x8019480c:result(0x6000d800 if u.reg_read(r.UC_PPC_REG_4)==0x8004249c else 0x6000d000);return
        if pc in (0x6000f160,0x6000f170):result(0x6000d900 if pc==0x6000f160 else 0x6000d910);return
        if pc==0x800206f8:
            at=u.reg_read(r.UC_PPC_REG_3);self.walks.append((bytes(u.mem_read(u.reg_read(r.UC_PPC_REG_4),12)),bytes(u.mem_read(u.reg_read(r.UC_PPC_REG_5),12)),struct.pack('>2f',self.floating(1),self.floating(2)),
                C.c_int16(u.reg_read(r.UC_PPC_REG_6)).value,C.c_int16(u.reg_read(r.UC_PPC_REG_7)).value,bool(struct.unpack('>I',u.mem_read(at,4))[0])))
            for i,s in enumerate(self.spots):u.mem_write(at+8+i*16,struct.pack('>h2xI2f',s.segment,s.direction,s.parameter,s.lane_offset))
            result(int(self.found));return
        return super()._hook(u,pc,size,data)
    def put_nav(self,nav,base):
        self.prepare(nav.geometry,self.segments[nav.route.segment*22:nav.route.segment*22+22]);u=self.u;raw=bytearray(u.mem_read(self.OWNER,752))
        for off,value in ((0x4c,nav.route.valid),(0x50,nav.route.race_filter),(0x54,nav.route.traffic_filter),(0x58,nav.route.cop_filter),(0x84,nav.route.nav_type),(0x88,nav.route.path_type),(0x8c,nav.route.lane_type)):
            struct.pack_into('>I',raw,off,value)
        struct.pack_into('>f',raw,0x94,nav.route.vehicle_half_width);raw[0x98]=nav.route.node_index;struct.pack_into('>H',raw,0x9a,nav.route.segment)
        raw[0x2c0:0x2c4]=bytes((nav.dead_end,nav.lane_index,nav.from_lane_index,nav.to_lane_index));u.mem_write(base,bytes(raw))
    def get_nav(self,old,base):
        n=Nav.from_buffer_copy(bytes(old));previous=self.OWNER;self.OWNER=base;n.geometry=self.snapshot(old.geometry);self.OWNER=previous
        u=self.u;raw=bytes(u.mem_read(base,752))
        for name,off in (('start',0xe0),('end',0xd4),('start_control',0xf8),('end_control',0xec)):
            for i in range(3):getattr(n.geometry.bounds[i],name)[:]=struct.unpack_from('>3f',raw,off+i*48)
        for name,off in (('valid',0x4c),('race_filter',0x50),('traffic_filter',0x54),('cop_filter',0x58),('nav_type',0x84),('path_type',0x88),('lane_type',0x8c)):
            setattr(n.route,name,struct.unpack_from('>I',raw,off)[0])
        n.route.segment=struct.unpack_from('>H',raw,0x9a)[0];n.route.node_index=raw[0x98];n.route.lane_offset=n.geometry.lane_offset
        n.dead_end,n.lane_index,n.from_lane_index,n.to_lane_index=raw[0x2c0:0x2c4];return n
    def roads(self,state,x,world,spots,found,seek_cache=None):
        # Reuse the seek fixture's real interface/world setup on a cached call.
        from vehicle_race_ai_seek_reference import State as SeekState,Input as SeekInput
        si=SeekInput();si.source_clock=1;si.perpetrator_is_racing=x.perpetrator_is_racing;si.source_racer_filter_enabled=x.source_racer_filter_enabled
        si.world_velocity[:]=x.world_velocity;self.priming=True;self.seek(SeekState(1,Vector(0,0,0)),si,state.current,world);self.priming=False
        self.input=si;si.source_clock=x.source_clock;self.spots=spots;self.found=found;self.walks=[];self.current_advances=self.future_advances=0;u=self.u;r=self.reg
        self.combined=seek_cache is not None
        self.put_nav(state.current,self.AI+0x148);self.put_nav(state.future,self.AI+0x438)
        u.mem_write(self.AI+0x114,struct.pack('>2f',state.last_full_update,state.last_update));u.mem_write(self.AI+0x12c,struct.pack('>6f',*state.far_direction,*state.far_position))
        if seek_cache is not None:u.mem_write(self.AI+0x11c,struct.pack('>f3f',seek_cache.last_update,*seek_cache.position))
        u.mem_write(self.AI+0x144,struct.pack('>2h',state.previous_segment,state.previous_node))
        u.mem_write(0x6000d800,struct.pack('>II',0,0x6000da00));u.mem_write(0x6000d900,struct.pack('>3f',*x.position));u.mem_write(0x6000d910,struct.pack('>3f',*x.forward))
        for off,slot in ((0x10,6),(0x138,7)):u.mem_write(0x6000da00+off,struct.pack('>h2xI',0,0x6000f100+slot*16))
        u.mem_write(0x7000f000,bytes(4096));self.allocation=0x60010000;self.pair1={};self.instructions=0
        for reg,value in ((r.UC_PPC_REG_1,0x7000ff00),(r.UC_PPC_REG_3,self.AI),(r.UC_PPC_REG_LR,0x6000fff0)):u.reg_write(reg,value)
        u.emu_start(0x800221ac if self.combined else 0x80021a28,0x6000fff0,count=3000000,timeout=3000000)
        if u.reg_read(r.UC_PPC_REG_PC)!=0x6000fff0:raise ValueError('UpdateRoads source budget exceeded')
        expected=State.from_buffer_copy(bytes(state));expected.current=self.get_nav(state.current,self.AI+0x148);expected.future=self.get_nav(state.future,self.AI+0x438)
        expected.last_full_update,expected.last_update=struct.unpack('>2f',u.mem_read(self.AI+0x114,8))
        expected.far_direction[:]=struct.unpack('>3f',u.mem_read(self.AI+0x12c,12));expected.far_position[:]=struct.unpack('>3f',u.mem_read(self.AI+0x138,12))
        expected.previous_segment,expected.previous_node=struct.unpack('>2h',u.mem_read(self.AI+0x144,4))
        if self.combined:
            self.combined=False
            return expected,struct.unpack('>I',u.mem_read(0x80415958,4))[0],self.walks,bytes(u.mem_read(self.AI+0x11c,16))
        return expected,struct.unpack('>I',u.mem_read(0x80415958,4))[0],self.walks
    def target(self,nav,spot,target):
        self.put_nav(nav,self.AI+0x148);u=self.u;r=self.reg
        u.mem_write(0x60007000,struct.pack('>h2xI2f',spot.segment,spot.direction,spot.parameter,spot.lane_offset))
        u.mem_write(0x60007100,struct.pack('>3f',*target));u.mem_write(0x7000f000,bytes(4096));self.pair1={};self.instructions=0
        for reg,value in ((r.UC_PPC_REG_1,0x7000ff00),(r.UC_PPC_REG_3,0x60007000),(r.UC_PPC_REG_4,self.AI+0x148),(r.UC_PPC_REG_5,0x60007100),(r.UC_PPC_REG_LR,0x6000fff0)):u.reg_write(reg,value)
        u.emu_start(0x80020604,0x6000fff0,count=3000000,timeout=3000000)
        if u.reg_read(r.UC_PPC_REG_PC)!=0x6000fff0:raise ValueError('Target init_nav source budget exceeded')
        return self.get_nav(nav,self.AI+0x148)

def verify(a):
    raw=a.network.read_bytes();counts=struct.unpack_from('<4I',raw,16);offsets=struct.unpack_from('<4I',raw,32)
    segments=raw[offsets[1]:offsets[1]+counts[1]*22];records=raw[offsets[3]:offsets[3]+counts[3]*8];coverage=dict(walker=0,not_found=0,incremental=0,throttled=0,rollback=0,current_advances=0,future_advances=0)
    with tempfile.TemporaryDirectory() as td,DolphinFrsqrteReference(a.dolphin) as sqrt:
        so=Path(td)/'roads.so';subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-fno-fast-math','-ffp-contract=off','-shared','-fPIC','-I'+str(ROOT/'include'),
            *[str(ROOT/'source_bmw'/n) for n in ('mw_original_ai_roads.c','mw_original_ai_navigation.c','mw_original_road_nav.c','mw_original_race_ai.c','mw_ai_adaptive_pid.c','mw_gekko_math.c')],'-lm','-o',str(so)],check=True)
        lib=C.CDLL(str(so));load=lib.mw_original_road_network_open;load.argtypes=[C.POINTER(Network),C.c_void_p,C.c_size_t];load.restype=C.c_bool
        buffer=C.create_string_buffer(raw);network=Network();assert load(C.byref(network),buffer,len(raw))
        allocations=[];sizes={}
        def working(name,types,prefix):
            length=getattr(lib,prefix+'_workspace_bytes');length.restype=C.c_size_t
            alignment=getattr(lib,prefix+'_workspace_alignment');alignment.restype=C.c_size_t
            size=length();align=alignment();raw=C.create_string_buffer(size+align-1);allocations.append(raw)
            at=(C.addressof(raw)+align-1)//align*align;sizes[prefix]=size
            call=getattr(lib,name);call.argtypes=types+[C.c_void_p,C.c_size_t];call.restype=C.c_bool
            return lambda *args:call(*args,at,size)
        init=working('mw_original_ai_path_spot_init_work',[C.POINTER(Network),C.POINTER(Spot),C.POINTER(Nav),C.POINTER(Cookies)],'mw_original_ai_path')
        target_init=working('mw_original_ai_path_spot_target_work',[C.POINTER(Network),C.POINTER(Spot),C.POINTER(C.c_float),C.POINTER(Nav),C.POINTER(Cookies)],'mw_original_ai_path')
        fn=working('mw_original_ai_roads_update_work',[C.POINTER(Network),C.POINTER(State),C.POINTER(World),C.POINTER(Input),Walk,C.c_void_p],'mw_original_ai_roads')
        from vehicle_race_ai_seek_reference import State as SeekState,Input as SeekInput
        combined=working('mw_original_ai_roads_seek_work',[C.POINTER(Network),C.POINTER(State),C.POINTER(World),C.POINTER(SeekState),C.POINTER(Input),C.POINTER(SeekInput),Walk,C.c_void_p,C.POINTER(C.c_bool)],'mw_original_ai_roads_seek')
        ref=Reference(a.dol.read_bytes(),sqrt,a.roads.read_bytes(),segments,records);rng=random.Random(0x21a28)
        for i in range(a.cases):
            spots=(Spot*3)(*[Spot((i*127+j*17)%counts[1],(i+j)%2,rng.random(),rng.uniform(-5,5)) for j in range(3)])
            if i%4<2:
                spots[1].segment=spots[0].segment;spots[1].direction=spots[0].direction;spots[1].parameter=spots[0].parameter
            state=State();state.current.route.vehicle_half_width=state.future.route.vehicle_half_width=1;state.current_cookies.cursor=state.future_cookies.cursor=-1
            assert init(C.byref(network),C.byref(spots[0]),C.byref(state.current),C.byref(state.current_cookies))
            assert init(C.byref(network),C.byref(spots[1]),C.byref(state.future),C.byref(state.future_cookies))
            state.previous_segment=spots[0].segment;state.previous_node=i%2;state.last_full_update=state.last_update=1
            state.far_position[:]=[state.future.geometry.position[0][j]+state.future.geometry.forward[j]*100 for j in range(3)]
            x=Input();x.source_clock=(1.01,1.1,2)[i%3];x.position[:]=state.current.geometry.position[0]
            for j in range(3):x.position[j]+=state.current.geometry.forward[j]*rng.uniform(-1,5)
            if i%5==0:x.position[0]+=30
            x.world_velocity[:]=[rng.uniform(-40,40),rng.uniform(-2,2),rng.uniform(-40,40)]
            if i%11==0:x.world_velocity[:]=[0,0,0]
            x.forward[:]=state.current.geometry.forward;x.perpetrator_is_racing=i%3!=0;x.source_racer_filter_enabled=i%2!=0
            world=World(bool(i%2),False,rng.randrange(2**32),None,None);found=i%7!=0;expected,seed,events=ref.roads(state,x,world,spots,found);observed=[]
            @Walk
            def walk(_,position,direction,near,far,segment,node,racing,out,result):
                observed.append((struct.pack('>3f',*position[:3]),struct.pack('>3f',*direction[:3]),struct.pack('>2f',near,far),segment,node,racing))
                C.memmove(out,C.byref(spots),C.sizeof(spots));result[0]=found;return True
            assert fn(C.byref(network),C.byref(state),C.byref(world),C.byref(x),walk,None),('rejected',i)
            if bytes(state)!=bytes(expected) or world.random_seed!=seed or observed!=events:
                diffs=[n for n,_ in State._fields_ if bytes(getattr(state,n))!=bytes(getattr(expected,n))] if False else []
                for n,t in State._fields_:
                    a0=getattr(state,n);b0=getattr(expected,n)
                    different=bytes(a0)!=bytes(b0) if issubclass(t,(C.Structure,C.Array)) else a0!=b0
                    if different:diffs.append(n)
                raise AssertionError((i,diffs,world.random_seed,seed,observed,events))
            coverage['walker']+=bool(events);coverage['not_found']+=bool(events) and not found
            coverage['current_advances']+=ref.current_advances;coverage['future_advances']+=ref.future_advances
            if not events:coverage['throttled' if state.last_update==1 else 'incremental']+=1
            saved=(bytes(state),bytes(world));x.source_clock=3
            @Walk
            def fail(*_):return False
            assert not fn(C.byref(network),C.byref(state),C.byref(world),C.byref(x),fail,None)
            assert saved==(bytes(state),bytes(world));coverage['rollback']+=1
            target=Vector(*[state.current.geometry.position[0][j]+rng.uniform(-20,20) for j in range(3)])
            nav=Nav.from_buffer_copy(bytes(state.current));nav.route.race_filter=i%2==0;expected_target=ref.target(nav,spots[0],target);cookies=Cookies();cookies.cursor=-1
            assert target_init(C.byref(network),C.byref(spots[0]),target,C.byref(nav),C.byref(cookies))
            if bytes(nav)!=bytes(expected_target):raise AssertionError((i,'target init_nav mismatch'))
            if i<32:
                seek=SeekState(0,Vector(4,5,6));seek_input=SeekInput();x.source_clock=3.1
                expected_owner,seed,events,expected_seek=ref.roads(state,x,world,spots,found,seek);observed.clear();changed=C.c_bool()
                assert combined(C.byref(network),C.byref(state),C.byref(world),C.byref(seek),C.byref(x),C.byref(seek_input),walk,None,C.byref(changed))
                if bytes(state)!=bytes(expected_owner) or world.random_seed!=seed or observed!=events or struct.pack('>f3f',seek.last_update,*seek.position)!=expected_seek:
                    raise AssertionError((i,'combined owner/seek mismatch',bytes(state)==bytes(expected_owner),world.random_seed,seed,struct.pack('>f3f',seek.last_update,*seek.position).hex(),expected_seek.hex()))
        report=dict(source_dol_sha256=DOL_SHA256,native_entry='caller-owned workspace',host_workspace_bytes=sizes,complete_original_UpdateRoads_calls=a.cases,complete_original_target_init_nav_calls=a.cases,complete_original_combined_owner_and_seek_calls=min(a.cases,32),float_bit_state_rng_or_dispatch_mismatches=0,coverage=coverage,
            limits=['Actual road_walker::walk_road path search remains supplied boundary; all path_spot/nav consumers execute unchanged original code',
                    'No main AI activation, owner constructor, avoidance or full trajectory claim'])
        a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_text(json.dumps(report,indent=2)+'\n');return report
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for n in ('dol','dolphin','roads','network','output'):p.add_argument('--'+n,type=Path,required=True)
    p.add_argument('--cases',type=int,default=512);a=p.parse_args();print(json.dumps(verify(a),indent=2))
