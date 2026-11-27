#!/usr/bin/env python3
"""Full unchanged original base+RBVehicle object collision modifier oracle."""
import argparse,ctypes as C,json,random,struct,subprocess,tempfile
from pathlib import Path
from vehicle_object_react_reference import Ref,Moment,Plane,original,ROOT
from vehicle_rigid_body_reference import State,make_state
from vehicle_body_world_reference import Spec
from vehicle_dolphin_frsqrte import DolphinFrsqrteReference
class Reaction(C.Structure):_fields_=[(x,C.c_float)for x in ['elasticity','roll','weight','mass','stun_speed','stun_time']]
class Reactions(C.Structure):_fields_=[('key',C.c_uint32),('rows',Reaction*4)]
class Policy(C.Structure):
 _fields_=[(x,C.c_bool)for x in ['animating','player','suspension','other_suspension']]+[(x,C.c_uint32)for x in ['wheels','other_wheels','other_type']]+[(x,C.c_bool)for x in ['reactions_present','other_vehicle']]+[('other_driver',C.c_uint32),('attribute_present',C.c_bool),('attribute',C.c_bool),('forward',C.c_float*3),('cg',C.c_float*3),('mass',C.c_float),('reactions',Reaction*4)]
class ModifierReference(Ref):
 def __init__(self,*args):
  super().__init__(*args);self.extra_allowed+=((0x80236974,0x80236ac8),(0x8023c558,0x8023cb8c),(0x80083c24,0x80083c74),(0x80267060,0x80267068),(0x802670a8,0x802670b8))
 def _hook(self,u,pc,size,data):
  r=self.reg;p=self.policy;ret=None
  if pc==0x80267050:ret=0x6000c100 if u.reg_read(r.UC_PPC_REG_3)==0x60004000 else 0x6000c300
  elif pc in [0x6000a000,0x6000a100,0x6000a200,0x6000a300,0x6000a400,0x6000a500,0x6000a600]:ret={0x6000a000:p.animating,0x6000a100:p.player,0x6000a200:p.wheels,0x6000a300:p.other_wheels,0x6000a400:p.other_driver,0x6000a500:0x6000c700,0x6000a600:0x6000c800}[pc]
  elif pc==0x8019480c:
   lr=u.reg_read(r.UC_PPC_REG_LR)
   if lr==0x8023c7bc:ret=0x6000c400 if p.other_suspension else 0
   elif lr==0x8023c898:ret=0x6000c500 if p.other_vehicle else 0
   else:raise ValueError(('Unexpected class interface lookup',hex(lr)))
  elif pc in [0x80056c20,0x800583ec,0x800584c8]:ret=u.reg_read(r.UC_PPC_REG_3)
  elif pc==0x800585a0:ret=int(p.attribute_present)
  elif pc==0x8003acb0:ret=0x6000c900
  if ret is not None:u.reg_write(r.UC_PPC_REG_3,int(ret));u.reg_write(r.UC_PPC_REG_PC,u.reg_read(r.UC_PPC_REG_LR));return
  super()._hook(u,pc,size,data)
 def modify(self,m,b,s,detach,other_immobile,plane,policy):
  self.policy=policy;u=self.u
  def table(at,entries):
   raw=bytearray(0x200)
   for offset,adjust,target in entries:struct.pack_into('>II',raw,offset,(adjust&65535)<<16,target)
   u.mem_write(at,bytes(raw))
  # The original numeric base getter itself executes with actual flags/spec.
  table(0x6000b000,[(0x70,-0x6c,0x80236974)])
  table(0x6000b200,[(0x10,-0x4c,0x80267050),(0x28,-0x4c,0x80267060),(0x48,-0x4c,0x802670a8)])
  table(0x6000b400,[(0x180,0,0x6000a000)])
  table(0x6000b600,[(0x50,0,0x6000a100),(0x90,0,0x6000a600)])
  table(0x6000b800,[(0xa0,0,0x6000a200)])
  table(0x6000ba00,[(0xa0,0,0x6000a300)])
  table(0x6000bc00,[(0xb8,0,0x6000a400)])
  table(0x6000be00,[(0x138,-0x58,0x6000a500),(0x140,-0x58,0x6000a600)])
  for k in range(2):
   owner=0x60004000+k*0x1000;raw=bytearray(0x1a4);struct.pack_into('>I',raw,0x50,0x6000b200);struct.pack_into('>I',raw,0x6c,0x6000b000);struct.pack_into('>I',raw,0x88,owner+0x200);struct.pack_into('>I',raw,0x94,owner+0x600);struct.pack_into('>I',raw,0x118,policy.other_type if k else 1);struct.pack_into('>f',raw,0x11c,detach)
   if not k:
    struct.pack_into('>I',raw,0x5c,0x6000be00);struct.pack_into('>II',raw,0x148,0x6000c000,0x6000c200 if policy.suspension else 0);struct.pack_into('>3ff',raw,0x170,*policy.cg,policy.mass);struct.pack_into('>II',raw,0x194,int(policy.reactions_present),0x6000c600)
   u.mem_write(owner,bytes(raw));u.mem_write(owner+0x200,struct.pack('>I',owner+0x400));data=bytearray(0xc0);struct.pack_into('>3f',data,0x10,*b.position);struct.pack_into('>H',data,0x1c,b.flags if k==0 else (2 if other_immobile else 0));u.mem_write(owner+0x400,bytes(data));params=bytearray(0x110);struct.pack_into('>4f',params,0x30,*s.obj_scale);struct.pack_into('>I',params,0x100,int(s.immobile if k==0 else False));u.mem_write(owner+0x600,bytes(params))
  for at,vt in [(0x6000c000,0x6000b400),(0x6000c100,0x6000b600),(0x6000c200,0x6000b800),(0x6000c300,0x6000b600),(0x6000c400,0x6000ba00),(0x6000c500,0x6000bc00)]:u.mem_write(at,struct.pack('>II',0,vt))
  u.mem_write(0x6000c600,struct.pack('>24f',*[x for row in policy.reactions for x in [row.elasticity,row.roll,row.weight,row.mass,row.stun_speed,row.stun_time]]));u.mem_write(0x6000c700,struct.pack('>3f',*policy.forward));u.mem_write(0x6000c800,struct.pack('>3f',1,0,0));u.mem_write(0x6000c900,struct.pack('>I',int(policy.attribute)));u.mem_write(0x60003000,original(m));u.mem_write(0x60003400,struct.pack('>8f',*plane.point,*plane.normal,*plane.friction));self.call(0x8023c6a4,[0x60004000,0x60005000,0x60003400,0x60003000]);return bytes(u.mem_read(0x60003000,276))
def main():
 ap=argparse.ArgumentParser();ap.add_argument('--dol',type=Path,required=True);ap.add_argument('--dolphin-reference',type=Path,required=True);ap.add_argument('--cases',type=int,default=1024);ap.add_argument('--reactions',type=Path);ap.add_argument('--output',type=Path,required=True);args=ap.parse_args()
 with tempfile.TemporaryDirectory()as t,DolphinFrsqrteReference(args.dolphin_reference)as est:
  so=Path(t)/'modifier.so';subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-ffp-contract=off','-shared','-fPIC','-Iinclude','source_bmw/mw_body_object_collision.c','source_bmw/mw_body_object_modifier.c','source_bmw/mw_body_object_reactions.c','-lm','-o',str(so)],cwd=ROOT,check=True);lib=C.CDLL(str(so));ctor=lib.mw_body_object_moment_construct;ctor.argtypes=[C.POINTER(State),C.c_float,C.c_bool,C.c_float,C.POINTER(Moment)];fn=lib.mw_body_object_modify_vehicle;fn.argtypes=[C.POINTER(Moment),C.POINTER(State),C.POINTER(Spec),C.c_float,C.c_bool,C.POINTER(Plane),C.POINTER(Policy)];ref=ModifierReference(args.dol.read_bytes(),est);rng=random.Random(0x23c6a4);errors=[];profiles=[]
  lib.mw_body_object_reactions_open.argtypes=[C.POINTER(Reactions),C.c_void_p,C.c_size_t]
  if args.reactions:
   for path in sorted(args.reactions.glob('*.nrx')):
    raw=path.read_bytes();buf=C.create_string_buffer(raw);r=Reactions();assert lib.mw_body_object_reactions_open(C.byref(r),buf,len(raw));assert bytes(r.rows)==raw[128:];profiles.append(r)
  for case in range(args.cases):
   b=make_state(rng,case);b.flags=rng.choice([0,2,0x80,0x82]);s=Spec();s.obj_scale[:]=[rng.uniform(.2,2)for _ in range(3)]+[rng.choice([0,.5,1,2])];s.immobile=bool(case%5==0);m=Moment();assert ctor(C.byref(b),rng.uniform(100,8000),bool(case%7==0),rng.choice([0,100]),C.byref(m));m.elasticity=rng.uniform(0,1);p=Policy();p.animating=case%11==0;p.player=case%3==0;p.suspension=case%5!=0;p.other_suspension=case%7!=0;p.wheels=case%5;p.other_wheels=(case//5)%5;p.other_type=rng.choice([0,1,1,2]);p.reactions_present=case%5!=0;p.other_vehicle=case%7!=0;p.other_driver=rng.choice([0,1,2,3,6]);p.attribute_present=case%3!=0;p.attribute=case%2==0;p.forward[:]=b.orientation[8:11];p.cg[:]=[rng.uniform(-1,1)for _ in range(3)];p.mass=rng.choice([0,0,rng.uniform(100,8000)])
   for row in p.reactions:row.elasticity=rng.uniform(-2,2);row.roll=rng.uniform(-2,2);row.weight=rng.uniform(-2,2);row.mass=rng.choice([0,.25,.5,1,2]);row.stun_speed=rng.uniform(0,10);row.stun_time=rng.uniform(0,10)
   if profiles and case%2==0:p.reactions[:]=profiles[(case//2)%len(profiles)].rows
   plane=Plane();plane.point[:]=[rng.uniform(-2000,2000)for _ in range(3)];plane.normal[:]=[rng.uniform(-1,1)for _ in range(3)];detach=C.c_float(rng.choice([0,100,10000])).value;other_immobile=case%4==0;expected=ref.modify(m,b,s,detach,other_immobile,plane,p);ok=fn(C.byref(m),C.byref(b),C.byref(s),detach,other_immobile,C.byref(plane),C.byref(p));actual=original(m)
   if not ok or actual!=expected:errors.append(dict(case=case,accepted=bool(ok),words=[[j//4,actual[j:j+4].hex(),expected[j:j+4].hex()]for j in range(0,276,4)if actual[j:j+4]!=expected[j:j+4]]))
  report=dict(cases=args.cases,actual_reaction_profiles=len(profiles),mismatches=len(errors),first=errors[:5],scope='Unchanged full RigidBody802369B8 plus RBVehicle8023C6A4 modifier, original ChooseReaction8023C558 and IsImmobile80236974. Explicit actual getter/Attrib boundaries, including wheel counts, animation, player, selected reactions, class2attribute1F989F01 and collisionCOG/mass; complete276-byte moment compared.')
  args.output.parent.mkdir(parents=True,exist_ok=True);args.output.write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
  if errors:raise SystemExit(1)
if __name__=='__main__':main()
