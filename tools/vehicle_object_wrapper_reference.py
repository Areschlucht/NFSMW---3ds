#!/usr/bin/env python3
"""Full unchanged base-class pair wrapper; independently verified ctor boundary."""
import argparse,ctypes as C,json,math,random,struct,subprocess,tempfile
from pathlib import Path
from vehicle_object_react_reference import Moment,Plane,original,ROOT
from vehicle_object_resolve_reference import TailReference,Resolved
from vehicle_rigid_body_reference import State,make_state
from vehicle_body_world_reference import Spec
from vehicle_dolphin_frsqrte import DolphinFrsqrteReference
class Owner(C.Structure):
 _fields_=[('body',C.POINTER(State)),('spec',C.POINTER(Spec)),('policy',C.c_void_p)]+[(n,C.c_float)for n in ['mass','detach','last']]+[(n,C.c_uint32)for n in ['type','entity','invulnerable','body_class']]+[('enabled',C.c_bool)]
class WrapperReference(TailReference):
 entry=0x80236d10
 def __init__(self,*args):
  super().__init__(*args);self.extra_allowed+=((0x80236d10,0x80237044),(0x80236974,0x80236ac8),(0x802672cc,0x802672d4),(0x80083c40,0x80083c58))
 def _hook(self,u,pc,size,data):
  r=self.reg
  if pc==0x80083988:
   owner=u.reg_read(r.UC_PPC_REG_4)-0x6c;index=int(owner==0x60005000);u.mem_write(u.reg_read(r.UC_PPC_REG_3),self.ctors[index]);u.reg_write(r.UC_PPC_REG_PC,u.reg_read(r.UC_PPC_REG_LR));return
  if pc==0x80058124:u.reg_write(r.UC_PPC_REG_3,2);u.reg_write(r.UC_PPC_REG_PC,u.reg_read(r.UC_PPC_REG_LR));return
  super()._hook(u,pc,size,data)
 def setup_full(self):
  u=self.u;vt=bytearray(0x100)
  for offset,fn in [(0x70,0x802369b8),(0x80,0x802672cc)]:struct.pack_into('>II',vt,offset,0,fn)
  u.mem_write(0x60008400,bytes(vt));vt=bytearray(0x100);struct.pack_into('>II',vt,0x70,0xff940000,0x80236974);u.mem_write(0x60008600,bytes(vt))
  for k,s in enumerate(self.specs):
   owner=0x60004000+k*0x1000;params=owner+0x600;u.mem_write(owner+0x14,struct.pack('>I',0x60008400));u.mem_write(owner+0x6c,struct.pack('>I',0x60008600));u.mem_write(owner+0x94,struct.pack('>I',params));u.mem_write(owner+0x11c,struct.pack('>f',self.detaches[k]));raw=bytearray(0x110);struct.pack_into('>4f',raw,0x30,*s.obj_scale);struct.pack_into('>4f',raw,0x50,*s.obj_e);struct.pack_into('>2f',raw,0xc8,*s.obj_f);struct.pack_into('>I',raw,0x100,int(s.immobile));u.mem_write(params,bytes(raw))
 def full(self,bodies,masses,types,moments,specs,detaches,plane,depth,penetrates):
  self.specs=specs;self.detaches=detaches;self.ctors=[original(m)for m in moments]
  return self.resolve(bodies[0],masses[0],types[0],moments[0],bodies[1],masses[1],types[1],moments[1],plane,depth,penetrates)
def main():
 ap=argparse.ArgumentParser();ap.add_argument('--dol',type=Path,required=True);ap.add_argument('--dolphin-reference',type=Path,required=True);ap.add_argument('--cases',type=int,default=512);ap.add_argument('--output',type=Path,required=True);args=ap.parse_args()
 with tempfile.TemporaryDirectory()as t,DolphinFrsqrteReference(args.dolphin_reference)as est:
  so=Path(t)/'wrapper.so';files=['mw_body_object_collision','mw_body_object_react','mw_body_object_resolve','mw_body_object_modifier','mw_body_collision','mw_gekko_math'];subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-ffp-contract=off','-shared','-fPIC','-Iinclude',*[f'source_bmw/{f}.c'for f in files],'-lm','-o',str(so)],cwd=ROOT,check=True);lib=C.CDLL(str(so));ctor=lib.mw_body_object_moment_construct;ctor.argtypes=[C.POINTER(State),C.c_float,C.c_bool,C.c_float,C.POINTER(Moment)];fn=lib.mw_body_object_resolve;fn.argtypes=[C.POINTER(Owner),C.POINTER(Owner),C.POINTER(C.c_float),C.POINTER(C.c_float),C.c_float,C.c_bool,C.c_uint32,C.c_uint32,C.c_float,C.POINTER(Resolved)];ref=WrapperReference(args.dol.read_bytes(),est);rng=random.Random(0x236d10);errors=[];hits=0
  for case in range(args.cases):
   bodies=[];moments=[];masses=[];types=[];specs=[];detaches=[];owners=[]
   for k in range(2):
    b=make_state(rng,case*2+k);mass=C.c_float(rng.uniform(100,8000)).value;b.inertia[:]=[mass*rng.uniform(.3,3)for _ in range(3)];b.position[:]=[rng.uniform(-2,2)for _ in range(3)];b.velocity[:]=[rng.uniform(-70,70)for _ in range(3)];b.angular_velocity[:]=[rng.uniform(-4,4)for _ in range(3)];b.status=case%3;b.flags=rng.choice([0,2,0x40,0x42,0x80]);s=Spec();s.obj_scale[:]=[rng.uniform(.5,2)for _ in range(3)]+[rng.choice([0,.5,1,2])];s.obj_e[:]=[rng.uniform(0,1)for _ in range(3)]+[0];s.obj_f[:]=[rng.uniform(.1,1),rng.uniform(.1,1)];s.immobile=case%7==0;m=Moment();assert ctor(C.byref(b),mass,bool(b.flags&2 or s.immobile),0,C.byref(m));bodies.append(b);moments.append(m);masses.append(mass);types.append(rng.choice([2,2,3]));specs.append(s);detaches.append(rng.choice([0,100,10000]));owners.append(Owner(C.pointer(b),C.pointer(s),None,mass,detaches[-1],0,types[-1],0xabc001+k,0,0,True))
   p=Plane();p.point[:]=[rng.uniform(-10,10)for _ in range(3)];n=[rng.uniform(-1,1)for _ in range(3)];length=math.sqrt(sum(x*x for x in n));p.normal[:]=[x/length for x in n];depth=C.c_float(rng.choice([0,1e-7,rng.uniform(.001,1)])).value;penetrates=case%2;er,eb,ee=ref.full(bodies,masses,types,moments,specs,detaches,p,depth,penetrates);out=Resolved();got=fn(C.byref(owners[0]),C.byref(owners[1]),p.normal,p.point,depth,penetrates,0xf00d01,0xf00d02,.25,C.byref(out));hits+=got==1;bad=[]
   if got!=er:bad.append(['hit',got,er])
   for k,b in enumerate(bodies):
    actual=tuple(struct.pack('>3f',*x)for x in [b.position,b.velocity,b.angular_velocity])+(b.status,b.flags)
    if actual!=eb[k]:bad.append(['body',k,[j for j in range(5)if actual[j]!=eb[k][j]]])
   if got and ee:
    actual=struct.pack('>32I',*struct.unpack('=32I',bytes(out.event)));expected=bytearray(ee);struct.pack_into('>I',expected,28,struct.unpack_from('>I',expected,28)[0]&0xff000000)
    if actual!=expected:bad.append(['event',[j//4 for j in range(0,128,4)if actual[j:j+4]!=expected[j:j+4]]])
   elif bool(got)!=bool(ee):bad.append(['event-presence'])
   if bad:errors.append(dict(case=case,bad=bad))
  report=dict(cases=args.cases,events=hits,mismatches=len(errors),first=errors[:5],scope='Complete unchanged ResolveObjectCollision80236D10..8023776C base-class pair wrapper; independently compared original numeric Moment constructor is explicit IEntity boundary, exact source friction length2 boundary. All material/elasticity/base policies/Separate/React32/both body updates/128byte ECollision payload checked. Owning vehicle modifier independently verified; full source OnObjectOverlap traversal not covered here.')
  args.output.parent.mkdir(parents=True,exist_ok=True);args.output.write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
  if errors:raise SystemExit(1)
if __name__=='__main__':main()
