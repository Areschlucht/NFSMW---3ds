#!/usr/bin/env python3
"""Whole IncNavPosition with original route, geometry and persistent cookies."""
import argparse,ctypes as C,json,random,struct,subprocess,tempfile
from pathlib import Path
from road_nav_route_reference import Reference as RouteReference,Network,Route,Nav,Pointer,Context,State,Vector,World,ROOT
from road_nav_cookie_reference import Cookies,pack,unpack
from street_systems_export import network
from vehicle_dolphin_frsqrte import DolphinFrsqrteReference
from vehicle_ppc_reference import DOL_SHA256
class Reference(RouteReference):
 original_entry=0x802fdc90
 def __init__(self,raw,sqrt,roads,segments,road_records):
  super().__init__(raw,sqrt,roads,segments,road_records);self.extra_allowed+=((0x802fd870,0x802fddd0),(0x802fae5c,0x802fae84),(0x80060a18,0x80060ac0))
 def before_original_call(self):
  c=self.cookies;u=self.u;u.mem_write(self.OWNER,struct.pack('>I',c.navigation_index));u.mem_write(self.OWNER+4,struct.pack('>I',0x60005000 if c.present else 0));u.mem_write(self.OWNER+8,pack(c.current));ring=struct.pack('>IiII',c.count,c.cursor,32,0)+b''.join(pack(v) for v in c.records);u.mem_write(0x60005000,ring);self.putfloating(2,self.spacing_source)
 def read_cookies(self):
  u=self.u;c=Cookies.from_buffer_copy(bytes(self.cookies));c.navigation_index=struct.unpack('>I',u.mem_read(self.OWNER,4))[0];c.current=unpack(bytes(u.mem_read(self.OWNER+8,64)));raw=bytes(u.mem_read(0x60005000,16+32*64));c.count,c.cursor=struct.unpack_from('>Ii',raw)
  for i in range(32):c.records[i]=unpack(raw[16+i*64:80+i*64])
  return c

def verify(dol,dolphin,roads,l2ra,output,cases):
 data=roads.read_bytes();nodes,segments,nodes_at,segments_at=struct.unpack_from('<4I',data,16);profiles,profiles_at=struct.unpack_from('<2I',data,32);source=l2ra.read_bytes();entries=network(source)[2];rawsegments=b''.join(data[segments_at+i*32:segments_at+i*32+22] for i in range(segments));rd=entries['RNrd'];road_records=source[rd['data_offset']:rd['data_offset']+rd['bytes']];buffers=[]
 def buffer(raw):
  value=(C.c_ubyte*len(raw)).from_buffer_copy(raw);buffers.append(value);return value
 n=Network(buffer(data[nodes_at:nodes_at+nodes*32]),buffer(rawsegments),buffer(data[profiles_at:profiles_at+profiles*64]),buffer(road_records),nodes,segments,profiles,rd['count'],22,buffer(bytes(64)));rng=random.Random(0x2fdc90);trail=Cookies();trail.cursor=-1;trail.present=True;coverage={'source_segment_transitions':0,'source_cookie_steps':0,'cookies':0,'negative_distance':0,'zero_direction':0,'gated':0}
 with tempfile.TemporaryDirectory(prefix='mw-road-advance-') as tmp,DolphinFrsqrteReference(dolphin) as sqrt:
  so=Path(tmp)/'nav.so';subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-fno-fast-math','-ffp-contract=off','-shared','-fPIC','-I'+str(ROOT/'include'),*[str(ROOT/'source_bmw'/name) for name in ('mw_original_road_nav.c','mw_original_race_ai.c','mw_ai_adaptive_pid.c','mw_gekko_math.c')],'-lm','-o',str(so)],check=True);lib=C.CDLL(str(so));advance=lib.mw_original_road_advance;advance.argtypes=[C.POINTER(Network),C.POINTER(Nav),C.POINTER(Cookies),C.POINTER(World),C.c_float,C.POINTER(C.c_float),C.c_float];advance.restype=C.c_bool;bound=lib.mw_original_road_set_bound;bound.argtypes=[C.POINTER(State),C.POINTER(Context),C.c_float,C.c_bool];bound.restype=C.c_bool;control=lib.mw_original_road_set_control;control.argtypes=[C.POINTER(State),C.POINTER(Context),C.c_bool];control.restype=C.c_bool
  for name in ('mw_original_road_rebuild','mw_original_road_evaluate'):fn=getattr(lib,name);fn.argtypes=[C.POINTER(State),C.c_uint16];fn.restype=C.c_bool
  ref=Reference(dol.read_bytes(),sqrt,data,rawsegments,road_records)
  for i in range(cases):
   r=Route();r.nav_type=2;r.path_type=i%7;r.lane_type=(i//7)%8;r.segment=(i*127)%segments;r.node_index=i%2;r.valid=i%37!=0;r.lane_offset=rng.uniform(-20,20);r.vehicle_half_width=rng.uniform(.5,3);r.shortcut_skill=.5;g=State();g.cookie_trail=i%5!=0;g.lane_offset=g.from_lane_offset=r.lane_offset;g.to_lane_offset=rng.uniform(-10,10);g.change_distance=30 if i%2 else 0;g.parameter=rng.choice([0,.5,1,rng.random()]);ctx=Context();ctx.segment=C.cast(C.byref(n.segments.contents,r.segment*22),Pointer);ctx.nav_type=r.nav_type;ctx.lane_type=r.lane_type;ctx.node_index=r.node_index;ctx.vehicle_half_width=r.vehicle_half_width;s=rawsegments[r.segment*22:r.segment*22+22]
   for j,node_id in enumerate(struct.unpack_from('>2H',s)):
    p=data[nodes_at+node_id*32:nodes_at+(node_id+1)*32];ctx.node_position[j][:]=struct.unpack_from('>3f',p);profile=struct.unpack_from('>h',p,14)[0];ctx.profile[j]=n.invalid_profile if profile<0 else C.cast(C.byref(n.profiles.contents,profile*64),Pointer)
   for endpoint in (False,True):assert bound(C.byref(g),C.byref(ctx),r.lane_offset,endpoint)
   for endpoint in (True,False):assert control(C.byref(g),C.byref(ctx),endpoint)
   flags=struct.unpack_from('>H',s,10)[0];assert lib.mw_original_road_rebuild(C.byref(g),flags) and lib.mw_original_road_evaluate(C.byref(g),flags)
   direction=Vector(*[rng.uniform(-1,1) for _ in range(3)])
   if i%7==0:direction[:]=[0,0,0]
   distance=C.c_float(rng.choice([-.5,0,1,10,30,rng.uniform(0,60)])).value;spacing=C.c_float(rng.choice([0,1,26,52,200])).value;w=World(bool(i%2),False,rng.randrange(2**32),None,None);trail.present=i%29!=0;ref.cookies=trail;ref.spacing_source=spacing;expected=ref.route(r,w,direction,g,distance);expected_cookies=ref.read_cookies();nav=Nav(g,r,False);assert advance(C.byref(n),C.byref(nav),C.byref(trail),C.byref(w),distance,direction,spacing),('advance rejected',i)
   actual=(bytes(nav.geometry),nav.route.segment,nav.route.node_index,nav.route.nav_type,nav.dead_end,w.random_seed);expected=(bytes(expected[0]),*expected[1:])
   if actual!=expected or bytes(trail)!=bytes(expected_cookies):raise AssertionError((i,'full advance mismatch',distance,spacing,'geometry',actual==expected,'cookies',bytes(trail)==bytes(expected_cookies)))
   coverage['source_segment_transitions']+=ref.transitions;coverage['source_cookie_steps']+=ref.cookie_steps;coverage['cookies']+=g.cookie_trail;coverage['negative_distance']+=distance<0;coverage['zero_direction']+=i%7==0;coverage['gated']+=not r.valid
 report={'source_dol_sha256':DOL_SHA256,'complete_original_IncNavPosition_calls':cases,'float_bit_or_semantic_state_mismatches':0,'coverage':coverage,'limitations':['Original uninitialized NavCookie.Padding44 is zeroed/excluded; all meaningful fields retained','Direction owner; traffic GetNextTraffic and occlusion still separate, no full race-AI activation claim']};output.parent.mkdir(parents=True,exist_ok=True);output.write_text(json.dumps(report,indent=2)+'\n');return report
if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--dol',type=Path,required=True);p.add_argument('--dolphin',type=Path,required=True);p.add_argument('--roads',type=Path,required=True);p.add_argument('--l2ra',type=Path,required=True);p.add_argument('--output',type=Path,required=True);p.add_argument('--cases',type=int,default=4096);a=p.parse_args();print(json.dumps(verify(a.dol,a.dolphin,a.roads,a.l2ra,a.output,a.cases),indent=2))
