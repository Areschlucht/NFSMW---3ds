#!/usr/bin/env python3
"""Unchanged original WRoadNav geometry rebuild/evaluation/lane-change calls."""
import argparse,ctypes as C,json,random,struct,subprocess,tempfile
from pathlib import Path
from vehicle_race_ai_spline_reference import Reference as SplineReference,ROOT,floats
from vehicle_dolphin_frsqrte import DolphinFrsqrteReference
from vehicle_ppc_reference import DOL_SHA256
Vector=C.c_float*3
class Bounds(C.Structure):_fields_=[(n,Vector) for n in ('start','end','start_control','end_control')]
class State(C.Structure):_fields_=[('parameter',C.c_float),('curvature',C.c_float),('position',Vector*3),('forward',Vector),('bounds',Bounds*3),('splines',(Vector*4)*3)]+[(n,C.c_float) for n in ('lane_offset','from_lane_offset','to_lane_offset','change_distance','change_increment')]+[('cookie_trail',C.c_bool)]
class Reference(SplineReference):
 OWNER=0x60001000
 def __init__(self,raw,sqrt):super().__init__(raw,sqrt);self.extra_allowed+=((0x802fd644,0x802fd870),(0x803040f8,0x8030416c),(0x8019321c,0x80193244),(0x80193458,0x80193498),(0x802fa314,0x802fa380))
 def prepare(self,state,segment):
  u=self.u;raw=bytearray(752);struct.pack_into('>I',raw,0x60,int(state.cookie_trail));struct.pack_into('>2f',raw,0x9c,state.parameter,state.curvature)
  for i in range(3):
   raw[0xa4+i*12:0xb0+i*12]=floats(state.position[i]);b=state.bounds[i]
   for name,off in (('end',0xd4),('start',0xe0),('end_control',0xec),('start_control',0xf8)):raw[off+i*48:off+i*48+12]=floats(getattr(b,name))
   spline=0x17c+i*108
   for p in range(4):raw[spline+p*16:spline+p*16+16]=floats([*state.splines[i][p],1])
   struct.pack_into('>I',raw,spline+104,0x60000900)
  raw[0xc8:0xd4]=floats(state.forward);struct.pack_into('>5f',raw,0x2c4,*[getattr(state,n) for n in ('lane_offset','from_lane_offset','to_lane_offset','change_distance','change_increment')]);u.mem_write(self.OWNER,bytes(raw));u.mem_write(0x60000900,struct.pack('>I',0x60000900));u.mem_write(0x60000100,segment);u.mem_write(0x80438fc8,struct.pack('>I',0x60008000))
 def snapshot(self,previous):
  out=State.from_buffer_copy(bytes(previous));raw=bytes(self.u.mem_read(self.OWNER,752));out.parameter,out.curvature=struct.unpack_from('>2f',raw,0x9c)
  for i in range(3):
   out.position[i][:]=struct.unpack_from('>3f',raw,0xa4+i*12)
   for p in range(4):out.splines[i][p][:]=struct.unpack_from('>3f',raw,0x17c+i*108+p*16)
  out.forward[:]=struct.unpack_from('>3f',raw,0xc8)
  for i,n in enumerate(('lane_offset','from_lane_offset','to_lane_offset','change_distance','change_increment')):setattr(out,n,struct.unpack_from('>f',raw,0x2c4+i*4)[0])
  return out
 def apply(self,state,segment,distance):
  self.prepare(state,segment);self.run(0x802fd644,self.OWNER,0x60000100);self.run(0x802fd6cc,self.OWNER,0x60000100);self.run(0x803040f8,self.OWNER,t=distance);changed=bool(self.u.reg_read(self.reg.UC_PPC_REG_3));return self.snapshot(state),changed
def verify(dol,dolphin,roads,output,cases):
 rng=random.Random(0x2fd6cc);data=roads.read_bytes();_,segments,nodes_at,segments_at=struct.unpack_from('<4I',data,16);coverage={'curved':0,'straight':0,'cookies':0,'lane_updates':0}
 with tempfile.TemporaryDirectory(prefix='mw-road-nav-') as tmp,DolphinFrsqrteReference(dolphin) as sqrt:
  so=Path(tmp)/'nav.so';subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-fno-fast-math','-ffp-contract=off','-shared','-fPIC','-I'+str(ROOT/'include'),*[str(ROOT/'source_bmw'/n) for n in ('mw_original_road_nav.c','mw_original_race_ai.c','mw_ai_adaptive_pid.c','mw_gekko_math.c')],'-lm','-o',str(so)],check=True)
  lib=C.CDLL(str(so));build=lib.mw_original_race_ai_road_spline;build.argtypes=[C.POINTER(Vector*2),C.POINTER(C.c_ubyte),C.POINTER(Vector*4)];build.restype=C.c_bool
  for name in ('mw_original_road_rebuild','mw_original_road_evaluate'):fn=getattr(lib,name);fn.argtypes=[C.POINTER(State),C.c_uint16];fn.restype=C.c_bool
  lane=lib.mw_original_road_lane_change;lane.argtypes=[C.POINTER(State),C.c_float,C.POINTER(C.c_bool)];lane.restype=C.c_bool;ref=Reference(dol.read_bytes(),sqrt)
  for i in range(cases):
   sid=(i*127)%segments;segment=data[segments_at+sid*32:segments_at+sid*32+22];ids=struct.unpack_from('>2H',segment);nodes=(Vector*2)(*[Vector(*struct.unpack_from('>3f',data,nodes_at+n*32)) for n in ids]);packed=(C.c_ubyte*22).from_buffer_copy(segment);points=(Vector*4)();assert build(C.byref(nodes),packed,C.byref(points));state=State();state.parameter=rng.choice([0,.5,1,rng.random()]);state.curvature=-123;state.cookie_trail=i%2==0
   for j in range(3):
    for k,n in enumerate(('start','start_control','end_control','end')):getattr(state.bounds[j],n)[:]=[v+(j-1)*rng.uniform(-3,3) for v in points[k]]
    state.position[j][:]=[11,22,33]
    for p in range(4):state.splines[j][p][:]=[44,55,66]
   state.forward[:]=[77,88,99];state.lane_offset=rng.uniform(-4,4);state.from_lane_offset=rng.uniform(-4,4);state.to_lane_offset=rng.uniform(-4,4);state.change_distance=rng.choice([0,1,10,30]);state.change_increment=rng.uniform(-1,32);distance=C.c_float(rng.uniform(-1,5)).value
   expected,changed=ref.apply(state,segment,distance);flags=struct.unpack_from('>H',segment,10)[0]
   assert lib.mw_original_road_rebuild(C.byref(state),flags) and lib.mw_original_road_evaluate(C.byref(state),flags);actual_change=C.c_bool();assert lane(C.byref(state),distance,C.byref(actual_change))
   if bytes(state)!=bytes(expected) or actual_change.value!=changed:raise AssertionError((i,sid,'geometry/lane mismatch',bytes(expected).hex(),bytes(state).hex()))
   coverage['curved' if flags&0x100 else 'straight']+=1
   if state.cookie_trail:coverage['cookies']+=1
   if changed:coverage['lane_updates']+=1
 report={'source_dol_sha256':DOL_SHA256,'complete_original_rebuild_calls':cases,'complete_original_evaluate_calls':cases,'complete_original_lane_change_calls':cases,'float_bit_or_state_mismatches':0,'coverage':coverage,'limitations':['Source bounds/control positions are explicit physical/profile-stage inputs; SetBoundPos/SetControlPos ownership not proven by this stage','No full route choice, cookie-trail/occlusion implementation or main-loop activation claim']}
 output.parent.mkdir(parents=True,exist_ok=True);output.write_text(json.dumps(report,indent=2)+'\n');return report
if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--dol',type=Path,required=True);p.add_argument('--dolphin',type=Path,required=True);p.add_argument('--roads',type=Path,required=True);p.add_argument('--output',type=Path,required=True);p.add_argument('--cases',type=int,default=4096);a=p.parse_args();print(json.dumps(verify(a.dol,a.dolphin,a.roads,a.output,a.cases),indent=2))
