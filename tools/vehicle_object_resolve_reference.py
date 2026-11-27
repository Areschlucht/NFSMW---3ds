#!/usr/bin/env python3
"""Unchanged original ResolveObjectCollision numeric tail after class modifiers.
Actual class-modified moments remain explicit test inputs; no claim they are
produced by the owning vehicle policy or that queued events are consumed.
"""
import argparse,ctypes as C,json,math,random,struct,subprocess,tempfile
from pathlib import Path
from vehicle_object_react_reference import Ref,Moment,Plane,original,ROOT
from vehicle_rigid_body_reference import State,make_state
from vehicle_body_world_reference import Event
from vehicle_dolphin_frsqrte import DolphinFrsqrteReference
class Resolved(C.Structure):_fields_=[('event',Event),('separated',C.c_bool),('reacted',C.c_bool),('detach_a',C.c_bool),('detach_b',C.c_bool)]
class TailReference(Ref):
 def __init__(self,*args):
  super().__init__(*args);self.extra_allowed+=((0x80237044,0x8023776c),(0x80236ac8,0x80236d10),(0x80234320,0x802343dc))
 def _hook(self,u,pc,size,data):
  r=self.reg
  if pc==0x6000a000:
   owner=u.reg_read(r.UC_PPC_REG_3);u.reg_write(r.UC_PPC_REG_3,0x60007000+(owner==0x60005000)*0x100);u.reg_write(r.UC_PPC_REG_PC,u.reg_read(r.UC_PPC_REG_LR));return
  if pc==0x6000a100:u.reg_write(r.UC_PPC_REG_3,0);u.reg_write(r.UC_PPC_REG_PC,u.reg_read(r.UC_PPC_REG_LR));return
  if pc==0x801eb8d0:u.reg_write(r.UC_PPC_REG_3,0x60009000);u.reg_write(r.UC_PPC_REG_PC,u.reg_read(r.UC_PPC_REG_LR));return
  if pc==0x801d5d24:
   self.event=bytes(u.mem_read(u.reg_read(r.UC_PPC_REG_4),128));u.reg_write(r.UC_PPC_REG_PC,u.reg_read(r.UC_PPC_REG_LR));return
  super()._hook(u,pc,size,data)
 def resolve(self,a,ma,ta,moma,b,mb,tb,momb,p,depth,penetrates):
  u=self.u;r=self.reg;sp=0x7000e000;u.mem_write(sp,bytes(0x500));self.event=None;self.instructions=0;self.pair1={}
  for k,(body,mass,typ)in enumerate([(a,ma,ta),(b,mb,tb)]):
   owner=0x60004000+k*0x1000;handle=owner+0x200;rawbody=owner+0x400
   raw=bytearray(0x120);struct.pack_into('>I',raw,0x88,handle);struct.pack_into('>I',raw,0x118,typ);struct.pack_into('>I',raw,0x50,0x60008000)
   u.mem_write(owner,bytes(raw));u.mem_write(handle,struct.pack('>I',rawbody))
   data=bytearray(0xc0);struct.pack_into('>3f',data,0x10,*body.position);struct.pack_into('>H',data,0x1c,body.flags|(8 if getattr(self,'entry',0x80237044)==0x80237044 else 0));struct.pack_into('>3ff',data,0x20,*body.velocity,mass);struct.pack_into('>3f',data,0x30,*body.angular_velocity);data[0x5d]=body.status;struct.pack_into('>16f',data,0x70,*body.orientation);u.mem_write(rawbody,bytes(data))
   u.mem_write(0x60007000+k*0x100,struct.pack('>3I',0,0x60008100,0xabc001+k))
   u.mem_write(0x60008200+k*0x100+0x48,struct.pack('>I',0xf00d01+k));u.mem_write(sp+0x440+k*4,struct.pack('>I',0x60008200+k*0x100))
  vt=bytearray(0x100);struct.pack_into('>II',vt,0x10,0xffb40000,0x6000a000);u.mem_write(0x60008000,bytes(vt));vt=bytearray(0x100);struct.pack_into('>II',vt,0xf0,0,0x6000a100);u.mem_write(0x60008100,bytes(vt))
  u.mem_write(sp+8,original(moma));u.mem_write(sp+0x120,original(momb));u.mem_write(sp+0x238,struct.pack('>8f',*p.point,*p.normal,*p.friction));u.mem_write(0x60006200,struct.pack('>3f',*p.normal));u.mem_write(0x60006300,struct.pack('>3f',*p.point));u.mem_write(sp+0x4ac,struct.pack('>I',0x6000fff0))
  if hasattr(self,'setup_full'):self.setup_full()
  for n,v in {1:sp,14:penetrates,15:sp+8,16:0,18:0x60005470,19:0x60004470,21:0x60006300,22:0x60006200,23:0x60005000,24:sp+0x238,25:0x60004000,26:0,27:0x60005400,28:0x60004400,31:sp+0x244}.items():u.reg_write(r.UC_PPC_REG_0+n,v)
  self.putfloating(29,depth);self.putfloating(30,0);entry=getattr(self,'entry',0x80237044)
  if entry==0x80236d10:
   for n,v in {3:0x60004000,4:0x60005000,5:0x60008200,6:0x60008300,7:0x60006200,8:0x60006300,9:penetrates}.items():u.reg_write(r.UC_PPC_REG_0+n,v)
   self.putfloating(1,depth)
  elif entry==0x802380f4:
   u.reg_write(r.UC_PPC_REG_3,0x60004000);u.reg_write(r.UC_PPC_REG_4,0x60005000)
  u.reg_write(r.UC_PPC_REG_LR,0x6000fff0);u.emu_start(entry,0x6000fff0,count=400000,timeout=4000000)
  if u.reg_read(r.UC_PPC_REG_PC)!=0x6000fff0:raise ValueError('Original resolve tail budget')
  out=[]
  for at in [0x60004400,0x60005400]:
   raw=bytes(u.mem_read(at,0xc0));out.append((raw[0x10:0x1c],raw[0x20:0x2c],raw[0x30:0x3c],raw[0x5d],struct.unpack_from('>H',raw,0x1c)[0]))
  return u.reg_read(r.UC_PPC_REG_3),out,self.event

def main():
 ap=argparse.ArgumentParser();ap.add_argument('--dol',type=Path,required=True);ap.add_argument('--dolphin-reference',type=Path,required=True);ap.add_argument('--cases',type=int,default=512);ap.add_argument('--output',type=Path,required=True);args=ap.parse_args()
 with tempfile.TemporaryDirectory()as t,DolphinFrsqrteReference(args.dolphin_reference)as est:
  so=Path(t)/'resolve.so';files=['mw_body_object_collision','mw_body_object_react','mw_body_object_resolve','mw_body_object_modifier','mw_body_collision','mw_gekko_math'];subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-ffp-contract=off','-shared','-fPIC','-Iinclude',*[f'source_bmw/{f}.c'for f in files],'-lm','-o',str(so)],cwd=ROOT,check=True);lib=C.CDLL(str(so));ctor=lib.mw_body_object_moment_construct;ctor.argtypes=[C.POINTER(State),C.c_float,C.c_bool,C.c_float,C.POINTER(Moment)];fn=lib.mw_body_object_resolve_modified;fn.argtypes=[C.POINTER(State),C.c_float,C.c_uint32,C.POINTER(Moment),C.c_uint32,C.c_uint32]*2+[C.POINTER(Plane),C.c_float,C.c_bool,C.POINTER(Resolved)]
  ref=TailReference(args.dol.read_bytes(),est);rng=random.Random(0x237044);errors=[];hits=0
  for case in range(args.cases):
   bodies=[];moments=[];masses=[];types=[]
   for k in range(2):
    b=make_state(rng,case*2+k);mass=C.c_float(rng.uniform(100,8000)).value;b.inertia[:]=[mass*rng.uniform(.3,3)for _ in range(3)];b.position[:]=[rng.uniform(-2,2)for _ in range(3)];b.velocity[:]=[rng.uniform(-70,70)for _ in range(3)];b.angular_velocity[:]=[rng.uniform(-4,4)for _ in range(3)];b.status=case%3;b.flags=rng.choice([0,2,0x40,0x42,0x80]);m=Moment();assert ctor(C.byref(b),mass,False,0,C.byref(m));m.immobile=int(case%4==k+1 or case%4==3);m.braking=rng.choice([0,0,10,1000]);m.fixed_cg=int(case%5==0);m.elasticity=rng.uniform(0,1);m.scale[:]=[rng.uniform(.5,3)for _ in range(3)];bodies.append(b);moments.append(m);masses.append(mass);types.append(rng.choice([2,2,3]))
   p=Plane();p.point[:]=[rng.uniform(-10,10)for _ in range(3)];n=[rng.uniform(-1,1)for _ in range(3)];length=math.sqrt(sum(x*x for x in n));p.normal[:]=[x/length for x in n];p.friction[:]=sorted([rng.uniform(.1,1),rng.uniform(.1,1)]);depth=C.c_float(rng.choice([0,1e-7,rng.uniform(.001,1)])).value;penetrates=case%2
   er,eb,ee=ref.resolve(bodies[0],masses[0],types[0],moments[0],bodies[1],masses[1],types[1],moments[1],p,depth,penetrates);out=Resolved();got=fn(C.byref(bodies[0]),masses[0],types[0],C.byref(moments[0]),0xabc001,0xf00d01,C.byref(bodies[1]),masses[1],types[1],C.byref(moments[1]),0xabc002,0xf00d02,C.byref(p),depth,penetrates,C.byref(out));hits+=got==1;bad=[]
   if got!=er:bad.append(['hit',got,er])
   for k,b in enumerate(bodies):
    actual=tuple(struct.pack('>3f',*x)for x in [b.position,b.velocity,b.angular_velocity])+(b.status,b.flags)
    if actual!=eb[k]:bad.append(['body',k,[j for j in range(5)if actual[j]!=eb[k][j]]])
   if got and ee:
    actual=struct.pack('>32I',*struct.unpack('=32I',bytes(out.event)));expected=bytearray(ee);w=struct.unpack_from('>I',expected,28)[0]&0xff000000;struct.pack_into('>I',expected,28,w)
    if actual!=expected:bad.append(['event',[j//4 for j in range(0,128,4)if actual[j:j+4]!=expected[j:j+4]]])
   elif bool(got)!=bool(ee):bad.append(['queued-event',bool(got),bool(ee)])
   if bad:errors.append(dict(case=case,bad=bad))
  report=dict(cases=args.cases,events=hits,mismatches=len(errors),first=errors[:5],scope='Unchanged ResolveObjectCollision80237044..80237748 after both class modifiers, including Separate, React32, both-body state, exact128-byte queue payload (unused low24typebits masked), source Detach flag mutation. Actual class modifiers and real ECollision consumers remain explicit unresolved owners.')
  args.output.parent.mkdir(parents=True,exist_ok=True);args.output.write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
  if errors:raise SystemExit(1)
if __name__=='__main__':main()
