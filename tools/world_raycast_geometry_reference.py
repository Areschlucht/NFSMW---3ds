#!/usr/bin/env python3
"""Unchanged original ray frame and general segment/CI/strip geometry oracle."""
import argparse,ctypes as C,json,math,random,struct,subprocess,tempfile
from pathlib import Path
from vehicle_object_react_reference import Ref,ROOT
from vehicle_dolphin_frsqrte import DolphinFrsqrteReference
from verify_source_wheel_world import Entry,Face,instances
class RayReference(Ref):
 def _hook(self,u,address,size,user):
  if address==0x802efb7c:
   self.last_ray_triangle=bytes(u.mem_read(u.reg_read(self.reg.UC_PPC_REG_4),48))
  if address==0x80307cc8:
   self.last_ray_normal=bytes(u.mem_read(u.reg_read(self.reg.UC_PPC_REG_3),12))
  return super()._hook(u,address,size,user)
 def __init__(self,*args):
  super().__init__(*args);self.extra_allowed+=((0x80307e0c,0x80308040),(0x802f0818,0x802f0db4),(0x802efb7c,0x802f0364),(0x8019304c,0x801934ec),(0x801917d0,0x80191810),(0x80191810,0x801918a0))
 def matrix(self,start,end):
  self.u.mem_write(0x60001000,struct.pack('>3f',*start));self.u.mem_write(0x60001100,struct.pack('>3f',*end));self.u.mem_write(0x60001200,bytes(64));hit=self.call(0x80307e0c,[0x60001000,0x60001100,0x60001200]);return hit,bytes(self.u.mem_read(0x60001200,64))
 def face(self,ci,asset,matrix,end,mask):
  raw=bytearray(ci);struct.pack_into('>I',raw,28,0x60010000);self.u.mem_write(0x60002000,bytes(raw));self.u.mem_write(0x60010000,asset);self.u.mem_write(0x60002100,matrix);self.u.mem_write(0x60002200,struct.pack('>3f',*end));self.u.mem_write(0x60002300,bytes(48));self.u.mem_write(0x60002400,struct.pack('>f',0));self.u.mem_write(0x60002500,struct.pack('>2I',mask,3));hit=self.call(0x802f0818,[0x60002500,0x60002100,0x60002200,0x60002000,0x60002300,0x60002400]);return hit,bytes(self.u.mem_read(0x60002300,48)),bytes(self.u.mem_read(0x60002400,4))
def main():
 ap=argparse.ArgumentParser();ap.add_argument('--dol',type=Path,required=True);ap.add_argument('--world',type=Path,required=True);ap.add_argument('--dolphin-reference',type=Path,required=True);ap.add_argument('--cases',type=int,default=1024);ap.add_argument('--output',type=Path,required=True);args=ap.parse_args()
 with tempfile.TemporaryDirectory()as t,DolphinFrsqrteReference(args.dolphin_reference)as est:
  so=Path(t)/'ray.so';subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-ffp-contract=off','-shared','-fPIC','-Iinclude','source_bmw/mw_world_raycast.c','source_bmw/world_collision_query.c','source_bmw/mw_gekko_math.c','-lm','-o',str(so)],cwd=ROOT,check=True);lib=C.CDLL(str(so));matrix_fn=lib.mw_world_raycast_segment_matrix;matrix_fn.argtypes=[C.POINTER(C.c_float)]*3;face_fn=lib.mw_world_raycast_instance_face;face_fn.argtypes=[C.POINTER(Entry),C.POINTER(C.c_float),C.POINTER(C.c_float),C.c_uint32,C.POINTER(Face),C.POINTER(C.c_float)];ref=RayReference(args.dol.read_bytes(),est);rng=random.Random(0x307e0c);rows=list(instances(args.world.read_bytes()));errors=[];hits=0;matrix_cases=0
  for case in range(args.cases):
   ci,asset=rows[case*137%len(rows)];nodes=struct.unpack_from('>H',asset)[0];ni=case*11%nodes;node=asset[16+ni*16:32+ni*16];center=struct.unpack_from('>3f',node);strip_at=16+struct.unpack_from('>H',node,14)[0];points=[[C.c_float(struct.unpack_from('>h',asset,strip_at+i*8+k*2)[0]/128+center[k]).value for k in range(3)]for i in range(3)];translation=struct.unpack_from('>3f',ci,48);target=[sum(p[k]for p in points)/3-translation[k]for k in range(3)]
   if case%5==0:target=[-x for x in translation]
   direction=[rng.uniform(-1,1)for _ in range(3)];start=(C.c_float*3)(*[target[k]+direction[k]*rng.uniform(1,30)for k in range(3)]);end=(C.c_float*3)(*[target[k]-direction[k]*rng.uniform(1,30)for k in range(3)])
   if case%17==0:start[:]=target;end[:]=target
   elif case%19==0:end[:]=(start[0],start[1]+100,start[2])
   elif case%23==0:end[:]=(start[0]+100,start[1],start[2])
   expected,raw=ref.matrix(start,end);m=(C.c_float*16)();got=matrix_fn(start,end,m);matrix_cases+=1;actual=struct.pack('>16f',*m)
   if got!=expected or(expected and actual!=raw):
    errors.append(dict(case=case,stage='matrix',hit=[got,expected],words=[[i//4,actual[i:i+4].hex(),raw[i:i+4].hex()]for i in range(0,64,4)if actual[i:i+4]!=raw[i:i+4]]));continue
   if not got:continue
   ci_buf=C.create_string_buffer(ci);asset_buf=C.create_string_buffer(asset);entry=Entry(C.addressof(ci_buf),C.addressof(asset_buf),len(asset),0,0,0,0,0,0,struct.unpack_from('>H',ci,18)[0],0,0);face=Face();gap=C.c_float();mask=0 if case%4 else rng.choice([0,1,2,4,8]);eh,ef,eg=ref.face(ci,asset,raw,end,mask);hit=face_fn(C.byref(entry),m,end,mask,C.byref(face),C.byref(gap));hits+=hit==1
   if hit!=eh:errors.append(dict(case=case,stage='face_hit',hit=[hit,eh]));continue
   if hit:
    words=[(i,struct.pack('>f',value),ef[i*4:i*4+4])for i,value in enumerate(struct.unpack('=12f',bytes(face)))if i not in [3,7,11]];bad=[i for i,x,y in words if x!=y]
    if bad or(face.mat,face.attr)!=(ef[44],ef[45])or struct.pack('>f',gap.value)!=eg:
     triangle=(C.c_float*9)(*[struct.unpack_from('>f',ref.last_ray_triangle,i*16+k*4)[0]for i in range(3)for k in range(3)])
     normal=(C.c_float*3)();lib.world_collision_ground_query_normal(triangle,normal)
     errors.append(dict(case=case,stage='face',words=bad,material=[face.mat,ef[44]],attributes=[face.attr,ef[45]],gap=[struct.pack('>f',gap.value).hex(),eg.hex()],normal=[struct.pack('>3f',*normal).hex(),ref.last_ray_normal.hex()]))
  report=dict(cases=args.cases,matrix_cases=matrix_cases,hits=hits,mismatches=len(errors),first=errors[:4],scope='Unchanged original MakeSegSpaceMatrix80307E0C and general FindFaceInCInst802F0818/FindFaceInTriStrip802EFCB0 on actual NWC identities/strips. Exact matrices, selected triangle xyz/attributes/materialindex/gap. Static identity CI scope; global segment admission and CheckHitWorld caller separate.')
  args.output.parent.mkdir(parents=True,exist_ok=True);args.output.write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
  if errors:raise SystemExit(1)
if __name__=='__main__':main()
