#!/usr/bin/env python3
"""Complete original lane bounds on original nodes, segments and lane profiles."""
import argparse,ctypes as C,json,random,struct,subprocess,tempfile
from pathlib import Path
from road_nav_geometry_reference import Reference as GeometryReference,State,Vector,ROOT
from vehicle_dolphin_frsqrte import DolphinFrsqrteReference
from vehicle_ppc_reference import DOL_SHA256
class Context(C.Structure):_fields_=[('segment',C.POINTER(C.c_ubyte)),('node_position',Vector*2),('profile',C.POINTER(C.c_ubyte)*2),('nav_type',C.c_uint32),('lane_type',C.c_uint32),('node_index',C.c_uint),('vehicle_half_width',C.c_float)]
class Reference(GeometryReference):
 def __init__(self,raw,sqrt,roads):
  super().__init__(raw,sqrt);self.extra_allowed+=((0x802fb9ac,0x802fc1c0),(0x80302330,0x80302718),(0x80302910,0x80303048),(0x802f9de8,0x802f9e30),(0x80042a9c,0x80042ad0),(0x8030275c,0x8030279c),(0x801932e0,0x8019330c))
  nodes,_,nodes_at,_=struct.unpack_from('<4I',roads,16);profiles,profiles_at=struct.unpack_from('<2I',roads,32);self.u.mem_map(0x61000000,0x200000);self.u.mem_write(0x61000000,roads[nodes_at:nodes_at+nodes*32]);self.u.mem_write(0x61100000,roads[profiles_at:profiles_at+profiles*64]);self.u.mem_write(0x80438fd0,struct.pack('>I',0x61000000));self.u.mem_write(0x80438fcc,struct.pack('>I',0x61100000))
 def bound(self,state,segment,context,offset,start,control=False):
  self.prepare(state,segment);u=self.u;r=self.reg
  u.mem_write(self.OWNER+0x98,bytes([context.node_index]));u.mem_write(self.OWNER+0x84,struct.pack('>I',context.nav_type));u.mem_write(self.OWNER+0x8c,struct.pack('>I',context.lane_type));u.mem_write(self.OWNER+0x94,struct.pack('>f',context.vehicle_half_width));u.mem_write(0x7000f000,bytes(4096));self.pair1={};self.instructions=0
  for reg,value in ((r.UC_PPC_REG_1,0x7000ff00),(r.UC_PPC_REG_3,self.OWNER),(r.UC_PPC_REG_4,0x60000100),(r.UC_PPC_REG_5,int(start)),(r.UC_PPC_REG_LR,0x6000fff0)):u.reg_write(reg,value)
  self.putfloating(1,offset);u.emu_start(0x80302330 if control else 0x80302910,0x6000fff0,count=100000,timeout=500000)
  if u.reg_read(r.UC_PPC_REG_PC)!=0x6000fff0:raise ValueError('Source bounds budget exceeded')
  result=State.from_buffer_copy(bytes(state));raw=bytes(u.mem_read(self.OWNER,752))
  for i in range(3):
   for name,off in (('start',0xe0),('end',0xd4),('start_control',0xf8),('end_control',0xec)):getattr(result.bounds[i],name)[:]=struct.unpack_from('>3f',raw,off+i*48)
  return result
 def snap(self,state,segment,context,offset):
  self.prepare(state,segment);u=self.u;r=self.reg;u.mem_write(0x80438fd4,struct.pack('>I',0x60000100));u.mem_write(self.OWNER+0x8c,struct.pack('>I',context.lane_type));u.mem_write(self.OWNER+0x94,struct.pack('>f',context.vehicle_half_width));u.mem_write(0x7000f000,bytes(4096));self.pair1={};self.instructions=0
  for reg,value in ((r.UC_PPC_REG_1,0x7000ff00),(r.UC_PPC_REG_3,self.OWNER),(r.UC_PPC_REG_4,0),(r.UC_PPC_REG_5,context.node_index),(r.UC_PPC_REG_LR,0x6000fff0)):u.reg_write(reg,value)
  self.putfloating(1,offset);u.emu_start(0x802fb9ac,0x6000fff0,count=100000,timeout=500000)
  if u.reg_read(r.UC_PPC_REG_PC)!=0x6000fff0:raise ValueError('Source lane snap budget exceeded')
  return struct.pack('>f',self.floating(1))
def verify(dol,dolphin,roads,output,cases):
 rng=random.Random(0x302910);data=roads.read_bytes();nodes,segments,nodes_at,segments_at=struct.unpack_from('<4I',data,16);profiles,profiles_at=struct.unpack_from('<2I',data,32);coverage={'cookies':0,'traffic_nav':0,'other_nav':0,'invalid_profiles':0};distinct=set()
 with tempfile.TemporaryDirectory(prefix='mw-road-bounds-') as tmp,DolphinFrsqrteReference(dolphin) as sqrt:
  so=Path(tmp)/'nav.so';subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-fno-fast-math','-ffp-contract=off','-shared','-fPIC','-I'+str(ROOT/'include'),*[str(ROOT/'source_bmw'/n) for n in ('mw_original_road_nav.c','mw_original_race_ai.c','mw_ai_adaptive_pid.c','mw_gekko_math.c')],'-lm','-o',str(so)],check=True)
  lib=C.CDLL(str(so));fn=lib.mw_original_road_set_bound;fn.argtypes=[C.POINTER(State),C.POINTER(Context),C.c_float,C.c_bool];fn.restype=C.c_bool;control=lib.mw_original_road_set_control;control.argtypes=[C.POINTER(State),C.POINTER(Context),C.c_bool];control.restype=C.c_bool;snap=lib.mw_original_road_snap_lane;snap.argtypes=[C.POINTER(Context),C.c_float,C.POINTER(C.c_float)];snap.restype=C.c_bool;ref=Reference(dol.read_bytes(),sqrt,data)
  for i in range(cases):
   sid=(i*127)%segments;segment=data[segments_at+sid*32:segments_at+sid*32+22];ids=struct.unpack_from('>2H',segment);packed=(C.c_ubyte*22).from_buffer_copy(segment);ctx=Context();ctx.segment=packed;buffers=[]
   for j,node in enumerate(ids):
    ctx.node_position[j][:]=struct.unpack_from('>3f',data,nodes_at+node*32);index=struct.unpack_from('>h',data,nodes_at+node*32+14)[0]
    if index<0:raw=bytes(64);coverage['invalid_profiles']+=1
    else:raw=data[profiles_at+index*64:profiles_at+(index+1)*64];distinct.add(index)
    buffer=(C.c_ubyte*64).from_buffer_copy(raw);buffers.append(buffer);ctx.profile[j]=buffer
   ctx.nav_type=i%4;ctx.lane_type=(i//4)%8;ctx.node_index=i%2;ctx.vehicle_half_width=rng.uniform(.5,4);state=State();state.cookie_trail=i%3!=0
   for b in state.bounds:
    for n in ('start','end','start_control','end_control'):getattr(b,n)[:]=[11,22,33]
   offset=C.c_float(rng.uniform(-50,50)).value;start=bool((i//2)%2);expected=ref.bound(state,segment,ctx,offset,start)
   assert fn(C.byref(state),C.byref(ctx),offset,start)
   if bytes(state)!=bytes(expected):raise AssertionError((i,sid,ctx.nav_type,ctx.lane_type,ctx.node_index,offset,start,'bounds',bytes(expected).hex(),bytes(state).hex()))
   # Produce both original bounds before testing each actual control endpoint.
   expected=ref.bound(state,segment,ctx,-offset,not start);assert fn(C.byref(state),C.byref(ctx),-offset,not start)
   assert bytes(state)==bytes(expected)
   for endpoint in (True,False):
    expected=ref.bound(state,segment,ctx,0,endpoint,control=True);assert control(C.byref(state),C.byref(ctx),endpoint)
    if bytes(state)!=bytes(expected):raise AssertionError((i,sid,ctx.node_index,endpoint,'controls',bytes(expected).hex(),bytes(state).hex()))
   expected_snap=ref.snap(state,segment,ctx,offset);actual_snap=C.c_float();assert snap(C.byref(ctx),offset,C.byref(actual_snap))
   if struct.pack('>f',actual_snap.value)!=expected_snap:raise AssertionError((i,sid,ctx.lane_type,ctx.node_index,offset,'snap',expected_snap.hex(),actual_snap.value))
   if state.cookie_trail:coverage['cookies']+=1
   coverage['traffic_nav' if ctx.nav_type==1 else 'other_nav']+=1
 report={'source_dol_sha256':DOL_SHA256,'complete_original_set_bound_calls':cases*2,'complete_original_set_control_calls':cases*2,'complete_original_snap_lane_calls':cases,'float_bit_or_state_mismatches':0,'actual_lane_profiles':len(distinct),'coverage':coverage,'limitations':['Actual source arrays and GetSegmentProfile execute unchanged; body half-width/lane state/requested offset are explicit owner inputs','No full navigation route/cookie-trail/occlusion or playable activation claim']}
 output.parent.mkdir(parents=True,exist_ok=True);output.write_text(json.dumps(report,indent=2)+'\n');return report
if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--dol',type=Path,required=True);p.add_argument('--dolphin',type=Path,required=True);p.add_argument('--roads',type=Path,required=True);p.add_argument('--output',type=Path,required=True);p.add_argument('--cases',type=int,default=4096);a=p.parse_args();print(json.dumps(verify(a.dol,a.dolphin,a.roads,a.output,a.cases),indent=2))
