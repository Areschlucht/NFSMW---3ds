#!/usr/bin/env python3
"""Whole original candidate InitAtSegment and Reverse on original Rockport."""
import argparse,ctypes as C,json,random,struct,subprocess,tempfile
from pathlib import Path
from road_nav_clone_reference import Reference as CloneReference
from road_nav_route_reference import Network,Nav,World,Vector,ROOT
from road_nav_cookie_reference import Cookies
from vehicle_dolphin_frsqrte import DolphinFrsqrteReference
from vehicle_ppc_reference import DOL_SHA256

class Reference(CloneReference):
    original_entry=0x80301d8c
    def __init__(self,raw,sqrt,roads,segments,records):
        super().__init__(raw,sqrt,roads,segments,records)
        self.extra_allowed+=((0x80300764,0x80300938),(0x803013e0,0x8030183c),
            (0x80301b6c,0x80301e74),(0x802fa734,0x802fa958),
            (0x802fa984,0x802fac8c),(0x802fa170,0x802fa1e8),
            (0x802fa26c,0x802fa314),(0x802fa088,0x802fa0c0),
            (0x802fc1c0,0x802fc2ac),(0x80193154,0x80193178))
        # The source cached spline's allocation/list-head is a memory ownership
        # boundary. Its build, controls and evaluation still execute unchanged.
        u=self.u;u.mem_write(0x804aa704,struct.pack('>I',1))
        u.mem_write(0x804aa700,struct.pack('>I',0x6000c000))
        u.mem_write(0x6000c000,struct.pack('>I',0x6000c000))
    def _hook(self,u,pc,size,user):
        if pc==0x80301e74:
            u.reg_write(self.reg.UC_PPC_REG_3,int(self.on_race_path))
            u.reg_write(self.reg.UC_PPC_REG_PC,u.reg_read(self.reg.UC_PPC_REG_LR));return
        return super()._hook(u,pc,size,user)
    def before_original_call(self):
        # CloneReference's selected-copy arguments do not apply here, but the
        # shared actual cookie-ring setup from AdvanceReference does.
        from road_nav_advance_reference import Reference as AdvanceReference
        AdvanceReference.before_original_call(self)
        u=self.u;r=self.reg
        u.mem_write(self.OWNER+0x2c0,bytes([self.destination.dead_end,self.destination.lane_index,self.destination.from_lane_index,self.destination.to_lane_index]))
        u.mem_write(0x804ffef4,struct.pack('>I',getattr(self,'filter_global',False)))
        if self.original_entry==0x80301d8c:
            u.mem_write(0x60000d00,struct.pack('>3f',*self.position))
            u.mem_write(0x60000d20,struct.pack('>3f',*self.direction))
            for reg,value in ((r.UC_PPC_REG_4,self.segment),(r.UC_PPC_REG_5,0x60000d00),
                              (r.UC_PPC_REG_6,0x60000d20),(r.UC_PPC_REG_7,int(self.keep_centre))):u.reg_write(reg,value)
    def apply(self,nav,cookies,segment,position,direction,keep_centre,reverse=False,filter_global=False,on_race_path=False):
        self.destination=nav;self.cookies=cookies;self.spacing_source=0
        self.segment=segment;self.position=position;self.direction=direction;self.keep_centre=keep_centre
        self.original_entry=0x802fc1c0 if reverse else 0x80301d8c
        self.filter_global=filter_global;self.on_race_path=on_race_path
        result=self.route(nav.route,World(False,False,123,None,None),direction,nav.geometry)
        raw=bytes(self.u.mem_read(self.OWNER,752))
        return result,self.read_cookies(),bytes(raw[0x2c1:0x2c4])

def verify(a):
    raw=a.network.read_bytes();counts=struct.unpack_from('<4I',raw,16);offsets=struct.unpack_from('<4I',raw,32)
    segments=raw[offsets[1]:offsets[1]+counts[1]*22];records=raw[offsets[3]:offsets[3]+counts[3]*8]
    rng=random.Random(0x301d8c);coverage=dict(curved=0,straight=0,reversed=0,cookies=0,centre=0,race_filter=0,reverse_skip=0)
    with tempfile.TemporaryDirectory() as td,DolphinFrsqrteReference(a.dolphin) as sqrt:
        so=Path(td)/'projection.so'
        subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-fno-fast-math','-ffp-contract=off','-shared','-fPIC','-I'+str(ROOT/'include'),
            *[str(ROOT/'source_bmw'/n) for n in ('mw_original_road_projection.c','mw_original_road_nav.c','mw_original_race_ai.c','mw_ai_adaptive_pid.c','mw_gekko_math.c')],'-lm','-o',str(so)],check=True)
        lib=C.CDLL(str(so));load=lib.mw_original_road_network_open;load.argtypes=[C.POINTER(Network),C.c_void_p,C.c_size_t];load.restype=C.c_bool
        buffer=C.create_string_buffer(raw);network=Network();assert load(C.byref(network),buffer,len(raw))
        fn=lib.mw_original_road_project_segment;fn.argtypes=[C.POINTER(Network),C.POINTER(Nav),C.POINTER(Cookies),C.c_uint16,C.POINTER(C.c_float),C.POINTER(C.c_float),C.c_bool];fn.restype=C.c_bool
        rev=lib.mw_original_road_project_reverse;rev.argtypes=[C.POINTER(Network),C.POINTER(Nav),C.POINTER(Cookies),C.c_bool,C.c_bool];rev.restype=C.c_bool
        ref=Reference(a.dol.read_bytes(),sqrt,a.roads.read_bytes(),segments,records)
        for i in range(a.cases):
            sid=(i*127)%counts[1];segment=segments[sid*22:sid*22+22];ids=struct.unpack_from('>2H',segment)
            nodes=[struct.unpack_from('>3f',raw,offsets[0]+node*32) for node in ids]
            fraction=rng.uniform(-.2,1.2)
            position=Vector(*[nodes[0][j]+(nodes[1][j]-nodes[0][j])*fraction+rng.uniform(-10,10) for j in range(3)])
            direction=Vector(*[rng.uniform(-1,1) for _ in range(3)])
            nav=Nav();nav.route.segment=sid;nav.route.nav_type=(0,2,3)[i%3];nav.route.path_type=i%7;nav.route.lane_type=(i//3)%8
            nav.route.race_filter=i%5==0;nav.route.vehicle_half_width=rng.uniform(.5,3);nav.geometry.cookie_trail=i%3==0
            nav.geometry.change_distance=17;nav.geometry.change_increment=5;nav.lane_index=7;nav.from_lane_index=8;nav.to_lane_index=9
            cookies=Cookies();cookies.cursor=-1;cookies.present=i%4==0
            keep_centre=bool(i%2);expected,expected_cookies,indices=ref.apply(nav,cookies,sid,position,direction,keep_centre)
            assert fn(C.byref(network),C.byref(nav),C.byref(cookies),sid,position,direction,keep_centre),('reject',i,sid)
            actual=(bytes(nav.geometry),nav.route.segment,nav.route.node_index,nav.route.nav_type,nav.dead_end,123)
            expected=(bytes(expected[0]),*expected[1:])
            actual_indices=bytes([nav.lane_index,nav.from_lane_index,nav.to_lane_index])
            if actual!=expected or bytes(cookies)!=bytes(expected_cookies) or actual_indices!=indices:
                # Byte offsets identify arithmetic-stage mismatches directly.
                diffs=[n for n,(x,y) in enumerate(zip(actual[0],expected[0])) if x!=y]
                raise AssertionError((i,sid,'project',diffs[:30],actual[1:],expected[1:],actual_indices,indices,bytes(cookies)==bytes(expected_cookies)))
            coverage['curved' if struct.unpack_from('>H',segment,10)[0]&0x100 else 'straight']+=1
            coverage['reversed']+=not nav.route.node_index;coverage['cookies']+=cookies.present;coverage['centre']+=keep_centre;coverage['race_filter']+=nav.route.race_filter
            filter_global=i%2==0;on_path=i%7==0
            expected,expected_cookies,indices=ref.apply(nav,cookies,sid,position,direction,keep_centre,True,filter_global,on_path)
            assert rev(C.byref(network),C.byref(nav),C.byref(cookies),filter_global,on_path)
            actual=(bytes(nav.geometry),nav.route.segment,nav.route.node_index,nav.route.nav_type,nav.dead_end,123);expected=(bytes(expected[0]),*expected[1:])
            if actual!=expected or bytes(cookies)!=bytes(expected_cookies):raise AssertionError((i,sid,'reverse',actual==expected,bytes(cookies)==bytes(expected_cookies)))
            coverage['reverse_skip']+=nav.route.race_filter and filter_global and not on_path and nav.route.path_type in (2,4)
        report=dict(source_dol_sha256=DOL_SHA256,complete_original_candidate_InitAtSegment_calls=a.cases,complete_original_Reverse_calls=a.cases,
            float_bit_or_semantic_state_mismatches=0,coverage=coverage,limits=[
                'Given actual candidate segment; grid search/walker scoring is a separate owner',
                'Non-traffic navigation types0/2/3; traffic InitLaneOffset lane pairing rejected',
                'Source cached spline allocation/list-head is explicit reference memory boundary',
                'Reverse source global and IsOnRacePath are explicit actual owner inputs; no main AI activation claim'])
        a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_text(json.dumps(report,indent=2)+'\n');return report
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for n in ('dol','dolphin','roads','network','output'):p.add_argument('--'+n,type=Path,required=True)
    p.add_argument('--cases',type=int,default=512);a=p.parse_args();print(json.dumps(verify(a),indent=2))
