#!/usr/bin/env python3
"""Unchanged original numeric constructor and complete dual-body React oracle."""
import argparse,ctypes as C,json,math,random,struct,subprocess,tempfile
from pathlib import Path
from map_recovery_contact_reference import OriginalContactReference
from vehicle_dolphin_frsqrte import DolphinFrsqrteReference
from vehicle_rigid_body_reference import State,make_state
ROOT=Path(__file__).resolve().parents[1]
class Moment(C.Structure):
 _fields_=[('matrix',C.c_float*16),('inverse',C.c_float*16)]+[(n,C.c_float*3)for n in ['inertia','cg','velocity','angular','position','scale']]+[('immobile',C.c_uint32),('braking',C.c_float),('mass',C.c_float),('inverse_mass',C.c_float)]+[(n,C.c_float*3)for n in ['closing','sliding','force','friction']]+[('friction_state',C.c_uint32),('elasticity',C.c_float),('fixed_cg',C.c_uint32)]
class Plane(C.Structure):_fields_=[('point',C.c_float*3),('normal',C.c_float*3),('friction',C.c_float*2)]
def native(raw):return b''.join(struct.pack('=I',w)for w in struct.unpack('>69I',raw))
def original(m):return struct.pack('>69I',*[C.c_uint32.from_buffer_copy(bytes(m)[i:i+4]).value for i in range(0,276,4)])
class Ref(OriginalContactReference):
 def __init__(self,raw,est):
  super().__init__(raw,est);self.extra_allowed+=((0x800837d0,0x80083988),(0x80084690,0x80085cb4),(0x80083680,0x800837d0),(0x80193088,0x801930a8),(0x801930e8,0x80193110),(0x801931c0,0x80193200),(0x801933d8,0x80193458),(0x801935a4,0x801935e8))
 def call(self,start,args,mass=None):
  self.pair1={};self.instructions=0;u=self.u;r=self.reg
  for n,v in [(1,0x7000f000),*[(3+i,a)for i,a in enumerate(args)]]:u.reg_write(r.UC_PPC_REG_0+n,v)
  if mass is not None:self.putfloating(1,mass)
  u.reg_write(r.UC_PPC_REG_LR,0x6000fff0);u.emu_start(start,0x6000fff0,count=300000,timeout=3000000)
  if u.reg_read(r.UC_PPC_REG_PC)!=0x6000fff0:raise ValueError('Original object math budget')
  return u.reg_read(r.UC_PPC_REG_3)
 def construct(self,b,mass):
  u=self.u;u.mem_write(0x60001000,struct.pack('>16f',*b.orientation))
  for i,name in enumerate(['inertia','local_cg','velocity','angular_velocity','position']):u.mem_write(0x60001100+i*0x100,struct.pack('>3f',*getattr(b,name)))
  u.mem_write(0x60003000,bytes(276));self.call(0x800837d0,[0x60003000,*range(0x60001000,0x60001600,0x100)],mass)
  return bytes(u.mem_read(0x60003000,276))
 def react(self,a,b,p,passes):
  u=self.u;u.mem_write(0x60003000,a);u.mem_write(0x60003200,b);u.mem_write(0x60003400,struct.pack('>8f',*p.point,*p.normal,*p.friction));result=self.call(0x80084690,[0x60003000,0x60003200,0x60003400,passes]);return result,bytes(u.mem_read(0x60003000,276)),bytes(u.mem_read(0x60003200,276))
def main():
 ap=argparse.ArgumentParser();ap.add_argument('--dol',type=Path,required=True);ap.add_argument('--dolphin-reference',type=Path,required=True);ap.add_argument('--cases',type=int,default=256);ap.add_argument('--output',type=Path,required=True);a=ap.parse_args()
 with tempfile.TemporaryDirectory()as t,DolphinFrsqrteReference(a.dolphin_reference)as est:
  so=Path(t)/'pair.so';subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-ffp-contract=off','-shared','-fPIC','-Iinclude','source_bmw/mw_body_object_collision.c','source_bmw/mw_body_object_react.c','source_bmw/mw_body_collision.c','source_bmw/mw_gekko_math.c','-lm','-o',str(so)],cwd=ROOT,check=True);lib=C.CDLL(str(so));lib.mw_body_object_moment_construct.argtypes=[C.POINTER(State),C.c_float,C.c_bool,C.c_float,C.POINTER(Moment)];lib.mw_body_object_moment_construct.restype=C.c_bool;lib.mw_body_object_react.argtypes=[C.POINTER(Moment),C.POINTER(Moment),C.POINTER(Plane),C.c_uint];ref=Ref(a.dol.read_bytes(),est);rng=random.Random(0x84690);errors=[];hits=0
  for case in range(a.cases):
   moments=[]
   for k in range(2):
    b=make_state(rng,case*2+k);mass=C.c_float(rng.uniform(100,8000)).value;b.inertia[:]=[mass*rng.uniform(.3,3)for _ in range(3)];b.position[:]=[rng.uniform(-2,2)for _ in range(3)];b.velocity[:]=[rng.uniform(-70,70)for _ in range(3)];b.angular_velocity[:]=[rng.uniform(-4,4)for _ in range(3)];m=Moment();ok=lib.mw_body_object_moment_construct(C.byref(b),mass,False,0,C.byref(m));expected=ref.construct(b,mass)
    if not ok or original(m)!=expected:raise ValueError(('Original moment constructor differs',case,k))
    m.immobile=int((case%7==1 and k==0)or(case%7==2 and k==1)or case%7==3);m.braking=rng.choice([0,0,10,1000]);m.fixed_cg=int(case%5==0);m.elasticity=rng.uniform(0,1);m.scale[:]=[rng.uniform(.5,3)for _ in range(3)];moments.append(m)
   # Source caller's two moment states and plane are all explicit inputs.
   p=Plane();p.point[:]=[rng.uniform(-10,10)for _ in range(3)];n=[rng.uniform(-1,1)for _ in range(3)];length=math.sqrt(sum(x*x for x in n));p.normal[:]=[x/length for x in n];p.friction[:]=sorted([rng.uniform(.1,1),rng.uniform(.1,1)]);passes=rng.choice([1,2,8,16,32]);expected,ea,eb=ref.react(original(moments[0]),original(moments[1]),p,passes);got=lib.mw_body_object_react(C.byref(moments[0]),C.byref(moments[1]),C.byref(p),passes);hits+=got==1
   bad=[]
   if got!=expected:bad.append(['hit',got,expected])
   for index,e in enumerate([ea,eb]):
    actual=original(moments[index]);diff=[i//4 for i in range(0,276,4)if actual[i:i+4]!=e[i:i+4]]
    if diff:bad.append(['body',index,'words',diff])
   if bad:errors.append(dict(case=case,bad=bad,passes=passes))
  report=dict(cases=a.cases,hits=hits,mismatches=len(errors),first=errors[:3],scope='Unchanged original numeric Moment constructor and full dual-body Moment.React80084690; provided source-order numerical states/plane inclimmobile/braking/fixedCG/elasticity. Does not implement classmodifier, contact generation, registration, dispatch or wholecar trajectories. Bounded Gekko math excludes FPSCR/subnormal/exact FMA ties.')
  a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
  if errors:raise SystemExit(1)
if __name__=='__main__':main()
