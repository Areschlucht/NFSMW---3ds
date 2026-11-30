#!/usr/bin/env python3
"""Whole original WRoadNav::GetNextOffset on the unchanged original road graph."""
import argparse,ctypes as C,json,random,struct,subprocess,tempfile
from pathlib import Path
from road_nav_bounds_reference import Reference as BoundsReference,State,Vector,Context,ROOT
from map_recovery_contact_reference import OriginalContactReference
from street_systems_export import network
from vehicle_dolphin_frsqrte import DolphinFrsqrteReference
from vehicle_ppc_reference import DOL_SHA256
Pointer=C.POINTER(C.c_ubyte)
class Network(C.Structure):_fields_=[(n,Pointer) for n in ('nodes','segments','profiles','roads')]+[(n,C.c_uint32) for n in ('node_count','segment_count','profile_count','road_count','segment_stride')]+[('invalid_profile',Pointer)]
class Route(C.Structure):_fields_=[(n,C.c_uint32) for n in ('nav_type','path_type','lane_type')]+[('segment',C.c_uint16),('node_index',C.c_uint8)]+[(n,C.c_bool) for n in ('valid','race_filter','traffic_filter','cop_filter')]+[(n,C.c_float) for n in ('lane_offset','vehicle_half_width','shortcut_skill')]+[('path_segments',C.POINTER(C.c_uint16)),('path_count',C.c_uint32)]
class World(C.Structure):_fields_=[('random_direction_enabled',C.c_bool),('race_parameters_present',C.c_bool),('random_seed',C.c_uint32),('shortcut_attributes',C.c_void_p),('context',C.c_void_p)]
class Choice(C.Structure):_fields_=[('segment',C.c_uint16),('node_index',C.c_uint8),('continuous',C.c_bool),('lane_offset',C.c_float)]
class Nav(C.Structure):_fields_=[('geometry',State),('route',Route),('dead_end',C.c_bool),('lane_index',C.c_uint8),('from_lane_index',C.c_uint8),('to_lane_index',C.c_uint8)]
class Reference(BoundsReference):
 def _hook(self,u,pc,size,data):
  if pc==0x802fe1a8:self.transitions+=1
  if pc==0x802fd870:self.cookie_steps=getattr(self,'cookie_steps',0)+1
  if pc==0x801a8688:
   self.shortcut=u.reg_read(self.reg.UC_PPC_REG_4);u.reg_write(self.reg.UC_PPC_REG_3,0x6000b000);u.reg_write(self.reg.UC_PPC_REG_PC,u.reg_read(self.reg.UC_PPC_REG_LR));return
  if pc==0x80057250:
   key=u.reg_read(self.reg.UC_PPC_REG_4);value=self.shortcut_values(self.shortcut)[0 if key==0x4efb950a else 1];u.mem_write(0x6000b100,struct.pack('>f',value));u.reg_write(self.reg.UC_PPC_REG_3,0x6000b100);u.reg_write(self.reg.UC_PPC_REG_PC,u.reg_read(self.reg.UC_PPC_REG_LR));return
  if pc==0x6000f000:
   self.putfloating(1,self.skill);u.reg_write(self.reg.UC_PPC_REG_PC,u.reg_read(self.reg.UC_PPC_REG_LR));return
  # Execute the real GetSegmentNodes against full raw arrays. The bounded
  # spline-only ancestor has a two-node interface fixture, inappropriate here.
  OriginalContactReference._hook(self,u,pc,size,data)
 def __init__(self,raw,sqrt,roads,segments,road_records):
  super().__init__(raw,sqrt,roads);self.extra_allowed+=((0x802fddd0,0x802fe2cc),(0x80302718,0x8030275c),(0x80303048,0x803030a0),(0x80193088,0x801930bc),(0x801931c0,0x801931ec),(0x802fb258,0x802fb93c),(0x803051d4,0x80305234),(0x80304210,0x80304300),(0x803043d4,0x803045b8),(0x802f9db8,0x802f9de8),(0x802fa0c0,0x802fa170),(0x802fa220,0x802fa274),(0x8005ccb8,0x8005cdb4))
  self.segments=segments;self.u.mem_write(0x61120000,segments);self.u.mem_write(0x61150000,road_records)
 def route(self,route,world,direction,geometry=None,distance=0):
  u=self.u;r=self.reg
  if geometry is not None:self.prepare(geometry,self.segments[route.segment*22:route.segment*22+22]);owner=bytearray(u.mem_read(self.OWNER,752))
  else:owner=bytearray(752)
  for off,value in ((0x4c,route.valid),(0x50,route.race_filter),(0x54,route.traffic_filter),(0x58,route.cop_filter),(0x84,route.nav_type),(0x88,route.path_type),(0x8c,route.lane_type),(0x2e4,route.path_count),(0x2e8,0x60004000 if route.path_segments else 0)):struct.pack_into('>I',owner,off,value)
  struct.pack_into('>f',owner,0x94,route.vehicle_half_width);owner[0x98]=route.node_index;struct.pack_into('>h',owner,0x9a,route.segment);struct.pack_into('>f',owner,0x2c4,route.lane_offset);u.mem_write(self.OWNER,bytes(owner));u.mem_write(0x80438fd4,struct.pack('>I',0x61120000));u.mem_write(0x80438fdc,struct.pack('>I',0x61150000));u.mem_write(0x80438fc8,struct.pack('>I',0x60008000));u.mem_write(0x8043901c,struct.pack('>I',int(world.random_direction_enabled)));u.mem_write(0x80415958,struct.pack('>I',world.random_seed));u.mem_write(0x8041d30c,struct.pack('>I',0x60008000));u.mem_write(0x60009aac,bytes(4));u.mem_write(0x60000300,struct.pack('>3f',*direction));u.mem_write(0x60000310,struct.pack('>fB3xI',route.lane_offset,route.node_index,0));
  if route.path_segments:u.mem_write(0x60004000,b''.join(struct.pack('>H',route.path_segments[i]) for i in range(route.path_count)))
  self.skill=route.shortcut_skill;self.transitions=0;self.cookie_steps=0
  if world.race_parameters_present:
   u.mem_write(0x60009aac,struct.pack('>I',0x60008010));u.mem_write(self.OWNER+0x90,struct.pack('>I',0x60009000));u.mem_write(0x60009054,struct.pack('>I',0x6000a000));u.mem_write(0x6000a1a8,struct.pack('>h2xI',0,0x6000f000))
  u.mem_write(0x7000f000,bytes(4096));self.pair1={};self.instructions=0
  for reg,value in ((r.UC_PPC_REG_1,0x7000ff00),(r.UC_PPC_REG_3,self.OWNER),(r.UC_PPC_REG_4,0x60000300),(r.UC_PPC_REG_5,0x60000310),(r.UC_PPC_REG_6,0x60000314),(r.UC_PPC_REG_7,0x60000318),(r.UC_PPC_REG_LR,0x6000fff0)):u.reg_write(reg,value)
  if hasattr(self,'before_original_call'):self.before_original_call()
  self.putfloating(1,distance);u.emu_start(getattr(self,'original_entry',0x802fb258 if geometry is None else 0x802fddd0),0x6000fff0,count=3000000,timeout=3000000)
  if u.reg_read(r.UC_PPC_REG_PC)!=0x6000fff0:raise ValueError('Source route budget exceeded')
  if geometry is None:return (u.reg_read(r.UC_PPC_REG_3)&65535,u.mem_read(0x60000314,1)[0],bool(struct.unpack('>I',u.mem_read(0x60000318,4))[0]),bytes(u.mem_read(0x60000310,4)),struct.unpack('>I',u.mem_read(self.OWNER+0x84,4))[0],struct.unpack('>I',u.mem_read(0x80415958,4))[0])
  result=self.snapshot(geometry);raw=bytes(u.mem_read(self.OWNER,752))
  for i in range(3):
   for name,off in (('start',0xe0),('end',0xd4),('start_control',0xf8),('end_control',0xec)):getattr(result.bounds[i],name)[:]=struct.unpack_from('>3f',raw,off+i*48)
  return result,struct.unpack_from('>H',raw,0x9a)[0],raw[0x98],struct.unpack_from('>I',raw,0x84)[0],bool(raw[0x2c0]),struct.unpack('>I',u.mem_read(0x80415958,4))[0]
def verify(dol,dolphin,roads,l2ra,output,cases,advance=False):
 data=roads.read_bytes();nodes,segments,nodes_at,segments_at=struct.unpack_from('<4I',data,16);profiles,profiles_at=struct.unpack_from('<2I',data,32);source=l2ra.read_bytes();parsed=network(source);entries=parsed[2]
 rawsegments=b''.join(data[segments_at+i*32:segments_at+i*32+22] for i in range(segments));rd=entries['RNrd'];road_records=source[rd['data_offset']:rd['data_offset']+rd['bytes']];buffers=[]
 def buffer(raw):
  value=(C.c_ubyte*len(raw)).from_buffer_copy(raw);buffers.append(value);return value
 n=Network(buffer(data[nodes_at:nodes_at+nodes*32]),buffer(rawsegments),buffer(data[profiles_at:profiles_at+profiles*64]),buffer(road_records),nodes,segments,profiles,rd['count'],22,buffer(bytes(64)));rng=random.Random(0x2fb258);coverage={'random_direction':0,'reversals':0,'changed_segment':0,'path_nav':0,'direction_nav':0,'race_parameters':0,'shortcut_attribute_calls':0}
 if advance:coverage.update(source_segment_transitions=0,cookies=0,active_lane_changes=0,zero_direction=0,negative_distance=0)
 with tempfile.TemporaryDirectory(prefix='mw-road-route-') as tmp,DolphinFrsqrteReference(dolphin) as sqrt:
  so=Path(tmp)/'nav.so';subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-fno-fast-math','-ffp-contract=off','-shared','-fPIC','-I'+str(ROOT/'include'),*[str(ROOT/'source_bmw'/name) for name in ('mw_original_road_nav.c','mw_original_race_ai.c','mw_ai_adaptive_pid.c','mw_gekko_math.c')],'-lm','-o',str(so)],check=True);lib=C.CDLL(str(so));fn=lib.mw_original_road_next_offset;fn.argtypes=[C.POINTER(Network),C.POINTER(Route),C.POINTER(World),C.POINTER(C.c_float),C.POINTER(Choice)];fn.restype=C.c_bool;ref=Reference(dol.read_bytes(),sqrt,data,rawsegments,road_records)
  private=lib.mw_original_road_private_advance;private.argtypes=[C.POINTER(Network),C.POINTER(Nav),C.POINTER(World),C.c_float,C.POINTER(C.c_float)];private.restype=C.c_bool
  bound=lib.mw_original_road_set_bound;bound.argtypes=[C.POINTER(State),C.POINTER(Context),C.c_float,C.c_bool];bound.restype=C.c_bool
  control=lib.mw_original_road_set_control;control.argtypes=[C.POINTER(State),C.POINTER(Context),C.c_bool];control.restype=C.c_bool
  for name in ('mw_original_road_rebuild','mw_original_road_evaluate'):f=getattr(lib,name);f.argtypes=[C.POINTER(State),C.c_uint16];f.restype=C.c_bool
  for i in range(cases):
   r=Route();r.nav_type=2;r.path_type=i%7;r.lane_type=(i//7)%8;r.segment=(i*127)%segments;r.node_index=i%2;r.valid=i%17!=0;r.race_filter=i%5==0;r.traffic_filter=i%7==0;r.cop_filter=i%11==0;r.lane_offset=rng.uniform(-25,25);r.vehicle_half_width=rng.uniform(.5,3);r.shortcut_skill=rng.random();path=None
   if i%4==0:
    r.nav_type=3;node=struct.unpack_from('>H',rawsegments,r.segment*22+r.node_index*2)[0];p=data[nodes_at+node*32:nodes_at+(node+1)*32];adjacent=struct.unpack_from('>'+str(p[16])+'H',p,18);other=next((v for v in adjacent if v!=r.segment),r.segment);path=(C.c_uint16*2)(r.segment,other);r.path_segments=path;r.path_count=2 if i%8 else 1
   def shortcut_values(number):return ((0,.25,.5,1,25,50,100)[(number+i)%7],(0,.25,.5,1,25,50,100)[(number*3+i+1)%7])
   @C.CFUNCTYPE(C.c_bool,C.c_void_p,C.c_uint,C.POINTER(C.c_float),C.POINTER(C.c_float))
   def attributes(context,number,minimum,maximum):
    minimum[0],maximum[0]=shortcut_values(number);coverage['shortcut_attribute_calls']+=1;return True
   ref.shortcut_values=shortcut_values
   direction=Vector(*[rng.uniform(-1,1) for _ in range(3)]);w=World(bool(i%2),bool(i%3),rng.randrange(2**32),C.cast(attributes,C.c_void_p),None)
   if advance:
    r.nav_type=2;r.path_segments=C.POINTER(C.c_uint16)();r.path_count=0;geometry=State();geometry.cookie_trail=i%3!=0;geometry.lane_offset=r.lane_offset;geometry.from_lane_offset=r.lane_offset;geometry.to_lane_offset=rng.uniform(-10,10);geometry.change_distance=0 if i%2 else 30;geometry.parameter=rng.choice([0,.5,1,rng.random()]);ctx=Context();ctx.segment=C.cast(C.byref(n.segments.contents,r.segment*22),Pointer);ctx.nav_type=r.nav_type;ctx.lane_type=r.lane_type;ctx.node_index=r.node_index;ctx.vehicle_half_width=r.vehicle_half_width;s=rawsegments[r.segment*22:r.segment*22+22]
    for j,node_id in enumerate(struct.unpack_from('>2H',s)):
     p=data[nodes_at+node_id*32:nodes_at+(node_id+1)*32];ctx.node_position[j][:]=struct.unpack_from('>3f',p);profile=struct.unpack_from('>h',p,14)[0];ctx.profile[j]=n.invalid_profile if profile<0 else C.cast(C.byref(n.profiles.contents,profile*64),Pointer)
    for endpoint in (False,True):assert bound(C.byref(geometry),C.byref(ctx),r.lane_offset,endpoint)
    for endpoint in (True,False):assert control(C.byref(geometry),C.byref(ctx),endpoint)
    flags=struct.unpack_from('>H',s,10)[0];assert lib.mw_original_road_rebuild(C.byref(geometry),flags) and lib.mw_original_road_evaluate(C.byref(geometry),flags)
    if i%7==0:direction[:]=[0,0,0]
    distance=C.c_float(rng.choice([-.5,0,1,10,50,200,rng.uniform(0,500)])).value;expected=ref.route(r,w,direction,geometry,distance);nav=Nav(geometry,r,False);assert private(C.byref(n),C.byref(nav),C.byref(w),distance,direction),('advance rejected',i,distance)
    actual=(bytes(nav.geometry),nav.route.segment,nav.route.node_index,nav.route.nav_type,nav.dead_end,w.random_seed);expected=(bytes(expected[0]),*expected[1:])
    if actual!=expected:raise AssertionError((i,'private advance mismatch',distance,actual,expected))
    coverage['random_direction']+=bool(i%2);coverage['changed_segment']+=nav.route.segment!=r.segment;coverage['direction_nav']+=1;coverage['race_parameters']+=bool(i%3);coverage['source_segment_transitions']+=ref.transitions;coverage['cookies']+=geometry.cookie_trail;coverage['active_lane_changes']+=geometry.change_distance>0;coverage['zero_direction']+=i%7==0;coverage['negative_distance']+=distance<0
    continue
   expected=ref.route(r,w,direction);choice=Choice()
   assert fn(C.byref(n),C.byref(r),C.byref(w),direction,C.byref(choice)),('native rejected',i)
   actual=(choice.segment,choice.node_index,choice.continuous,struct.pack('>f',choice.lane_offset),r.nav_type,w.random_seed)
   if actual!=expected:raise AssertionError((i,'route mismatch',expected,actual))
   coverage['random_direction']+=bool(i%2);coverage['reversals']+=not choice.continuous;coverage['changed_segment']+=choice.segment!=(i*127)%segments;coverage['path_nav' if i%4==0 else 'direction_nav']+=1;coverage['race_parameters']+=bool(i%3)
 report={'source_dol_sha256':DOL_SHA256,'complete_original_PrivateIncNavPosition_calls' if advance else 'complete_original_GetNextOffset_calls':cases,'float_bit_or_state_mismatches':0,'coverage':coverage,'limitations':['Actual original complete route function executes with unchanged topology/lane profiles/road shortcut records and RNG','Race-parameter shortcut attributes and AI shortcut skill are explicit boundary inputs; actual race content providers remain required','Not complete cookie-trail/occlusion or playable normal-race AI activation']};output.parent.mkdir(parents=True,exist_ok=True);output.write_text(json.dumps(report,indent=2)+'\n');return report
if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--dol',type=Path,required=True);p.add_argument('--dolphin',type=Path,required=True);p.add_argument('--roads',type=Path,required=True);p.add_argument('--l2ra',type=Path,required=True);p.add_argument('--output',type=Path,required=True);p.add_argument('--cases',type=int,default=4096);p.add_argument('--advance',action='store_true');a=p.parse_args();print(json.dumps(verify(a.dol,a.dolphin,a.roads,a.l2ra,a.output,a.cases,a.advance),indent=2))
