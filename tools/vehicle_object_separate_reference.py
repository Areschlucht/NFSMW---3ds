#!/usr/bin/env python3
"""Unchanged Separate80236AC8 against native owning two-body correction."""
import argparse,ctypes as C,json,random,struct,subprocess,tempfile
from pathlib import Path
from vehicle_object_react_reference import Ref,ROOT
from vehicle_rigid_body_reference import State,make_state
from vehicle_dolphin_frsqrte import DolphinFrsqrteReference
class SeparateReference(Ref):
 def __init__(self,*args):
  super().__init__(*args);self.extra_allowed+=((0x80236ac8,0x80236d10),)
 def separate(self,a,ma,ta,ia,b,mb,tb,ib,n,p,depth,penetrates):
  u=self.u
  for k,(body,mass,typ)in enumerate([(a,ma,ta),(b,mb,tb)]):
   owner=0x60004000+k*0x1000;handle=owner+0x200;rawbody=owner+0x400
   raw=bytearray(0x120);struct.pack_into('>I',raw,0x88,handle);struct.pack_into('>I',raw,0x118,typ)
   u.mem_write(owner,bytes(raw));u.mem_write(handle,struct.pack('>I',rawbody))
   data=bytearray(0x40);struct.pack_into('>3f',data,0x10,*body.position);struct.pack_into('>3ff',data,0x20,*body.velocity,mass);u.mem_write(rawbody,bytes(data))
  u.mem_write(0x60006200,struct.pack('>3f',*n));u.mem_write(0x60006300,struct.pack('>3f',*p))
  ret=self.call(0x80236ac8,[0x60004000,ia,0x60005000,ib,0x60006200,0x60006300,penetrates],depth)
  return ret,[bytes(u.mem_read(x,12))for x in [0x60004410,0x60005410,0x60006300]]
def main():
 ap=argparse.ArgumentParser();ap.add_argument('--dol',type=Path,required=True);ap.add_argument('--dolphin-reference',type=Path,required=True);ap.add_argument('--cases',type=int,default=2048);ap.add_argument('--output',type=Path,required=True);args=ap.parse_args()
 with tempfile.TemporaryDirectory()as t,DolphinFrsqrteReference(args.dolphin_reference)as est:
  so=Path(t)/'pair.so';subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-ffp-contract=off','-shared','-fPIC','-Iinclude','source_bmw/mw_body_object_collision.c','-lm','-o',str(so)],cwd=ROOT,check=True);lib=C.CDLL(str(so));fn=lib.mw_body_object_separate;vec=C.c_float*3
  fn.argtypes=[C.POINTER(State),C.c_float,C.c_uint32,C.c_bool,C.POINTER(State),C.c_float,C.c_uint32,C.c_bool,C.POINTER(C.c_float),C.POINTER(C.c_float),C.c_float,C.c_bool]
  ref=SeparateReference(args.dol.read_bytes(),est);rng=random.Random(0x236ac8);errors=[];hits=0
  for case in range(args.cases):
   a=make_state(rng,case*2);b=make_state(rng,case*2+1);ma=C.c_float(rng.uniform(10,9000)).value;mb=C.c_float(rng.uniform(10,9000)).value;ta,tb=rng.choice([(2,2),(2,3),(1,1),(0,2)]);ia,ib=rng.choice([(0,0),(0,0),(1,0),(0,1),(1,1)]);n=vec(*[rng.uniform(-1,1)for _ in range(3)]);p=vec(*[rng.uniform(-1000,1000)for _ in range(3)]);depth=C.c_float(rng.choice([0,1e-7,1e-6,rng.uniform(1e-5,10)])).value;penetrates=case%2
   if case%17==0:a.velocity[:]=[0,0,0];b.velocity[:]=[0,0,0]
   if case%19==0:b.velocity[:]=a.velocity[:]
   er,expected=ref.separate(a,ma,ta,ia,b,mb,tb,ib,n,p,depth,penetrates)
   got=fn(C.byref(a),ma,ta,ia,C.byref(b),mb,tb,ib,n,p,depth,penetrates);hits+=got==1
   raw=[struct.pack('>3f',*x)for x in [a.position,b.position,p]]
   if got!=er or raw!=expected:errors.append(dict(case=case,hit=[got,er],different=[i for i in range(3)if raw[i]!=expected[i]]))
  report=dict(cases=args.cases,separated=hits,mismatches=len(errors),first=errors[:3],scope='Unchanged original Separate80236AC8; complete both-body positions and contact point compared bitwise. Actual source type/mass/immobile inputs. Not full dynamic wrapper or trajectory.')
  args.output.parent.mkdir(parents=True,exist_ok=True);args.output.write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
  if errors:raise SystemExit(1)
if __name__=='__main__':main()
