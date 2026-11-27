#!/usr/bin/env python3
"""Full unchanged shape0/box/sphere source dispatch, including output aliases."""
import argparse,ctypes as C,json,math,random,struct,subprocess,tempfile
from pathlib import Path
from vehicle_object_react_reference import Ref,ROOT
from vehicle_dolphin_frsqrte import DolphinFrsqrteReference
class Geometry(C.Structure):
 _fields_=[('position',C.c_float*4),('normal',(C.c_float*4)*3),('extent',(C.c_float*4)*3),('point',C.c_float*4),('hitnormal',C.c_float*4),('dimension',C.c_float*3),('shape',C.c_uint16),('penetrates',C.c_uint16),('delta',C.c_float*3),('overlap',C.c_float)]
def original(g):
 return struct.pack('>39f2H4f',*struct.unpack('=39f2H4f',bytes(g)))
class GeometryReference(Ref):
 def __init__(self,*args):
  super().__init__(*args);self.extra_allowed+=((0x80089658,0x8008a6ac),(0x801930a8,0x80193498),(0x80314950,0x803149e4))
 def query(self,a,b,out,alias):
  u=self.u
  for address,g in [(0x60003000,a),(0x60003200,b),(0x60003400,out)]:u.mem_write(address,original(g))
  target=[0x60003400,0x60003000,0x60003200][alias]
  hit=self.call(0x8008a630,[0x60003000,0x60003200,target]);return hit,bytes(u.mem_read(target,176))
def make(rng,shape):
 g=Geometry();g.shape=shape;g.position[:]=[rng.uniform(-4,4),rng.uniform(-4,4),rng.uniform(-4,4),1 if shape==2 else 0];yaw=rng.uniform(-math.pi,math.pi);c=C.c_float(math.cos(yaw)).value;s=C.c_float(math.sin(yaw)).value
 for k,row in enumerate([(c,0,-s,0),(0,1,0,0),(s,0,c,0)]):g.normal[k][:]=row
 g.dimension[:]=[rng.uniform(.1,4)for _ in range(3)]
 for k in range(3):g.extent[k][:]=[v*g.dimension[k]for v in g.normal[k]]
 g.delta[:]=[rng.uniform(-3,3)for _ in range(3)];g.point[:]=[rng.uniform(-3,3)for _ in range(4)];g.hitnormal[:]=[rng.uniform(-3,3)for _ in range(4)];g.overlap=123;g.penetrates=1
 return g
def main():
 ap=argparse.ArgumentParser();ap.add_argument('--dol',type=Path,required=True);ap.add_argument('--dolphin-reference',type=Path,required=True);ap.add_argument('--cases',type=int,default=2048);ap.add_argument('--output',type=Path,required=True);args=ap.parse_args()
 with tempfile.TemporaryDirectory()as t,DolphinFrsqrteReference(args.dolphin_reference)as est:
  so=Path(t)/'geometry.so';subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-ffp-contract=off','-shared','-fPIC','-Iinclude','source_bmw/mw_body_object_geometry.c','source_bmw/mw_vehicle_world_intersection.c','source_bmw/mw_gekko_math.c','-lm','-o',str(so)],cwd=ROOT,check=True);fn=C.CDLL(str(so)).mw_body_object_intersection;fn.argtypes=[C.POINTER(Geometry)]*3
  ref=GeometryReference(args.dol.read_bytes(),est);rng=random.Random(0x8a630);errors=[];hits=0;unowned_w=0
  for case in range(args.cases):
   sa,sb=rng.choice([(0,1),(1,0),(1,1),(1,2),(2,1),(2,2),(2,2),(2,2)]);a=make(rng,sa);b=make(rng,sb);out=make(rng,0);alias=case%3
   if case%7==0:b.position[:]=a.position[:]
   er,expected=ref.query(a,b,out,alias);target=[out,a,b][alias];got=fn(C.byref(a),C.byref(b),C.byref(target));hits+=got==1
   actual=original(target)
   # Source80089CE4 copies the fourth word of a stack Vector3 into point.w;
   # that word is uninitialized source storage, never a physics input. Source
   # consumer takes xyz only. Native initializes this non-owned padding to0.
   if sa==sb==1 and er and actual[124:128]!=expected[124:128]:
    unowned_w+=1;expected=expected[:124]+actual[124:128]+expected[128:]
   if got!=er or actual!=expected:errors.append(dict(case=case,shapes=[sa,sb],alias=alias,hit=[got,er],words=[[i//4,actual[i:i+4].hex(),expected[i:i+4].hex()]for i in range(0,176,4)if actual[i:i+4]!=expected[i:i+4]]))
  report=dict(cases=args.cases,hits=hits,source_unowned_point_w=unowned_w,mismatches=len(errors),first=errors[:5],scope='Unchanged full Geometry.FindIntersection8008A630 dispatch for shape0/box1/sphere2, all defined output fields bitwise including aliases; source box-box point.w uninitialized copy80089CE4 excluded, coincident spheres and swept box/sphere states. Not owning pair iteration/response or trajectories.')
  args.output.parent.mkdir(parents=True,exist_ok=True);args.output.write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
  if errors:raise SystemExit(1)
if __name__=='__main__':main()
