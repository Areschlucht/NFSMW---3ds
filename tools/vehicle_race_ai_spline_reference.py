#!/usr/bin/env python3
"""Original road spline build/evaluation/curvature on actual Rockport segments."""
import argparse,ctypes as C,hashlib,json,random,struct,subprocess,tempfile
from pathlib import Path
from map_recovery_contact_reference import OriginalContactReference
from vehicle_dolphin_frsqrte import DolphinFrsqrteReference
from vehicle_ppc_reference import DOL_SHA256
ROOT=Path(__file__).resolve().parents[1]
def floats(v):return struct.pack('>'+str(len(v))+'f',*v)
class Sample(C.Structure):_fields_=[(n,C.c_float*3) for n in ('position','derivative','second_derivative')]+[('curvature_xz',C.c_float)]
class Reference(OriginalContactReference):
 def __init__(self,raw,sqrt):
  if hashlib.sha256(raw).hexdigest()!=DOL_SHA256:raise ValueError('Unexpected original executable')
  super().__init__(raw,sqrt);self.extra_allowed=((0x802fa380,0x802fa630),(0x80193e04,0x801944c0),(0x801930e8,0x80193110),(0x801934ec,0x80193540),(0x801933d8,0x80193458))
 def _hook(self,u,pc,size,data):
  if pc==0x802f9db8:
   u.mem_write(u.reg_read(self.reg.UC_PPC_REG_5),struct.pack('>II',0x60000200,0x60000300));u.reg_write(self.reg.UC_PPC_REG_PC,u.reg_read(self.reg.UC_PPC_REG_LR));return
  super()._hook(u,pc,size,data)
 def run(self,entry,r3=0x60000400,r4=0,r5=0,t=0):
  u=self.u;r=self.reg;self.pair1={};self.instructions=0;u.mem_write(0x7000f000,bytes(4096))
  for reg,v in ((r.UC_PPC_REG_1,0x7000ff00),(r.UC_PPC_REG_3,r3),(r.UC_PPC_REG_4,r4),(r.UC_PPC_REG_5,r5),(r.UC_PPC_REG_LR,0x6000fff0)):u.reg_write(reg,v)
  self.putfloating(1,t);u.emu_start(entry,0x6000fff0,count=100000,timeout=500000)
  if u.reg_read(r.UC_PPC_REG_PC)!=0x6000fff0:raise ValueError('Original spline budget exhausted')
 def apply(self,segment,nodes,t):
  u=self.u;u.mem_write(0x60000100,segment);u.mem_write(0x60000200,floats(nodes[0]));u.mem_write(0x60000300,floats(nodes[1]));spline=bytearray(108);struct.pack_into('>I',spline,104,0x60000900);u.mem_write(0x60000400,bytes(spline));u.mem_write(0x60000900,struct.pack('>I',0x60000900))
  self.run(0x802fa380,0x60000000,0x60000100,0x60000400)
  built=b''.join(bytes(u.mem_read(0x60000400+i*16,12)) for i in range(4));result=[]
  for entry in (0x80193f68,0x8019412c,0x8019428c):
   self.run(entry,r4=0x60000600,t=t);result.append(bytes(u.mem_read(0x60000600,12)))
  self.run(0x801943ec,t=t);result.append(floats([self.floating(1)]));return built,b''.join(result)
def verify(dol,dolphin,roads,output,cases):
 rng=random.Random(0x1943ec);data=roads.read_bytes();nodes,segments,nodes_at,segments_at=struct.unpack_from('<4I',data,16)
 if data[:4]!=b'MWT1':raise ValueError('Unexpected source road pack')
 distinct=set();degenerate=0
 with tempfile.TemporaryDirectory(prefix='mw-ai-spline-') as tmp,DolphinFrsqrteReference(dolphin) as sqrt:
  so=Path(tmp)/'spline.so';subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-fno-fast-math','-ffp-contract=off','-shared','-fPIC','-I'+str(ROOT/'include'),*[str(ROOT/'source_bmw'/n) for n in ('mw_original_race_ai.c','mw_ai_adaptive_pid.c','mw_gekko_math.c')],'-lm','-o',str(so)],check=True)
  lib=C.CDLL(str(so));point_type=(C.c_float*3)*4;node_type=(C.c_float*3)*2;build=lib.mw_original_race_ai_road_spline;build.argtypes=[C.POINTER(node_type),C.POINTER(C.c_ubyte),C.POINTER(point_type)];build.restype=C.c_bool;fn=lib.mw_original_race_ai_spline_sample;fn.argtypes=[C.POINTER(point_type),C.c_float,C.POINTER(Sample)];fn.restype=C.c_bool;ref=Reference(dol.read_bytes(),sqrt)
  for i in range(cases):
   sid=(i*127)%segments;distinct.add(sid);seg=data[segments_at+sid*32:segments_at+sid*32+22];indices=struct.unpack_from('>2H',seg);positions=[struct.unpack_from('>3f',data,nodes_at+n*32) for n in indices];t=C.c_float(rng.choice([0,1,.5,rng.random()])).value
   expected_points,expected=ref.apply(seg,positions,t);nodes_c=node_type(*[(C.c_float*3)(*p) for p in positions]);packed=(C.c_ubyte*22).from_buffer_copy(seg);points=point_type();assert build(C.byref(nodes_c),packed,C.byref(points));actual_points=b''.join(floats(p) for p in points)
   if actual_points!=expected_points:raise AssertionError(('build',i,sid,expected_points.hex(),actual_points.hex()))
   sample=Sample();assert fn(C.byref(points),t,C.byref(sample));actual=b''.join(floats(getattr(sample,n)) for n in ('position','derivative','second_derivative'))+floats([sample.curvature_xz])
   if actual!=expected:raise AssertionError(('sample',i,sid,t,expected.hex(),actual.hex()))
   if sample.curvature_xz==1000:degenerate+=1
 report={'source_dol_sha256':DOL_SHA256,'source_road_pack_sha256':hashlib.sha256(data).hexdigest(),'complete_original_road_spline_builds':cases,'complete_original_position_calls':cases,'complete_original_derivative_calls':cases,'complete_original_second_derivative_calls':cases,'complete_original_curvature_calls':cases,'actual_source_segments':len(distinct),'float_bit_mismatches':0,'original_degenerate_curvature_cases':degenerate,'limitations':['Node positions provided at original GetNodePositions interface; all original build/evaluation/curvature arithmetic unchanged','Center road spline geometry only; lane/route choice and navigation advancement remain separate source stages']}
 output.parent.mkdir(parents=True,exist_ok=True);output.write_text(json.dumps(report,indent=2)+'\n');return report
if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--dol',type=Path,required=True);p.add_argument('--dolphin',type=Path,required=True);p.add_argument('--roads',type=Path,required=True);p.add_argument('--output',type=Path,required=True);p.add_argument('--cases',type=int,default=1024);a=p.parse_args();print(json.dumps(verify(a.dol,a.dolphin,a.roads,a.output,a.cases),indent=2))
