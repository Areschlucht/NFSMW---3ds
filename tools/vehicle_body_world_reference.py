#!/usr/bin/env python3
"""Original OnWCollide/ResolveWorldCollision numeric response comparison.
Bounded unchanged original caller, player modifier, React16 and vector leaves.
Original entity getters, Attrib array length, Moment constructor producer and
surface ownership are explicit supplied boundaries, not fabricated metadata.
"""
import argparse,ctypes as C,json,random,struct,subprocess,tempfile
from pathlib import Path
from vehicle_world_contact_reference import ModifyOriginal,Contact,Body
from vehicle_rigid_body_reference import State,make_state
from world_collision_response_reference import OriginalBodyCoreReference
from vehicle_dolphin_frsqrte import DolphinFrsqrteReference
ROOT=Path(__file__).resolve().parents[1]
class Spec(C.Structure):
 _fields_=[('physical',C.c_uint32),('spec',C.c_uint32)]+[(n,C.c_float*4)for n in ['pad','drag','scale','obj_scale','ground_e','obj_e','angular_drag','wall_e','ground_scale','cg']]+[(n,C.c_float*2)for n in ['obj_f','wall_f','ground_f']]+[(n,C.c_float)for n in ['gravity','damping','sleep']]+[(n,C.c_uint32)for n in ['base','box']]+[(n,C.c_bool)for n in ['no_ground','immobile','no_world','instance_3d','no_obj']]
class Event(C.Structure):
 _fields_=[('p',C.c_float*3),('surface_a',C.c_uint32),('n',C.c_float*3),('type',C.c_uint32),('closing',C.c_float*3),('force',C.c_float),('arm_a',C.c_float*3),('entity_a',C.c_uint32),('arm_b',C.c_float*3),('entity_b',C.c_uint32),('vel_a',C.c_float*3),('impulse_a',C.c_float),('vel_b',C.c_float*3),('impulse_b',C.c_float),('sliding',C.c_float*3),('surface_b',C.c_uint32)]
class Ref(ModifyOriginal):
 def __init__(self,raw,est):
  super().__init__(raw,est);self.extra_allowed+=((0x80237ca4,0x802380f4),(0x80238420,0x80238654),(0x80083c74,0x80084690),(0x80083680,0x800837d0),(0x801930e8,0x8019310c),(0x801931c0,0x80193200),(0x801933d8,0x80193458),(0x801935a4,0x801935e8),(0x80234f0c,0x80235030))
 def _hook(self,u,pc,size,data):
  r=self.reg
  if pc==0x80238468: # supplied actual resolved SimSurface ownership
   at=u.reg_read(r.UC_PPC_REG_3);u.mem_write(at,struct.pack('>3I',0,self.surface,0x60018000));u.reg_write(r.UC_PPC_REG_PC,0x8023846c);return
  if pc==0x80237ce8: # explicit Moment producer, independently original ctor
   u.mem_write(u.reg_read(r.UC_PPC_REG_3),self.moment);u.reg_write(r.UC_PPC_REG_PC,0x80237cec);return
  if pc in (0x80237d20,0x80237d48,0x80237d88):
   u.reg_write(r.UC_PPC_REG_3,2);u.reg_write(r.UC_PPC_REG_PC,pc+4);return
  if pc==0x6000a000: # IEntity getter actual handle supplied
   u.reg_write(r.UC_PPC_REG_3,0x60019000);u.reg_write(r.UC_PPC_REG_PC,u.reg_read(r.UC_PPC_REG_LR));return
  if pc==0x80238620: # capture original ECollision dispatch exactly once
   self.event=bytes(u.mem_read(u.reg_read(r.UC_PPC_REG_1)+0xc0,128));u.reg_write(r.UC_PPC_REG_3,0x6001a000);u.reg_write(r.UC_PPC_REG_PC,0x80238624);return
  if pc in (0x80238628,0x80238634):u.reg_write(r.UC_PPC_REG_PC,pc+4);return
  super()._hook(u,pc,size,data)
 def run(self,b,s,c,player,forward,mass,surface,moment):
  self.pair1={};self.instructions=0;self.player=int(player);self.surface=c.material;self.moment=moment;self.event=None;u=self.u;r=self.reg
  owner=bytearray(0x140);struct.pack_into('>I',owner,0x14,0x60012000);struct.pack_into('>I',owner,0x50,0x60012200);struct.pack_into('>I',owner,0x88,0x60012400);struct.pack_into('>I',owner,0x94,0x60011400);struct.pack_into('>3f',owner,0x100,*b.local_cg);u.mem_write(self.OWNER,bytes(owner));u.mem_write(0x60012400,struct.pack('>I',0x60014000))
  vtable=bytearray(0xb0);struct.pack_into('>I',vtable,0x7c,0x8023c33c);struct.pack_into('>I',vtable,0x94,0x80237ca4);u.mem_write(0x60012000,bytes(vtable));vtable=bytearray(0x160);struct.pack_into('>I',vtable,0x14,0x6000a000);struct.pack_into('>h',vtable,0x150,-0x4c);struct.pack_into('>I',vtable,0x154,0x80234f0c);u.mem_write(0x60012200,bytes(vtable));u.mem_write(0x60019000,struct.pack('>3I',0,0,0x12345678))
  body=bytearray(0xb0)
  for name,at in [('position',0x10),('velocity',0x20),('angular_velocity',0x30),('orientation',0x70)]:struct.pack_into('>'+str(len(getattr(b,name)))+'f',body,at,*getattr(b,name))
  struct.pack_into('>f',body,0x2c,mass);struct.pack_into('>H',body,0x1c,b.flags);u.mem_write(0x60014000,bytes(body))
  spec=bytearray(0x110);struct.pack_into('>3f',spec,0x20,*s.scale[:3]);struct.pack_into('>3f',spec,0x70,*s.wall_e[:3]);struct.pack_into('>2f',spec,0xd8,*s.wall_f);u.mem_write(0x60011400,bytes(spec));u.mem_write(0x60018000,bytes(0xf0));u.mem_write(0x600180e8,struct.pack('>f',surface))
  u.mem_write(0x60011100,struct.pack('>3f',*forward));u.mem_write(0x60011200,struct.pack('>3f',*b.velocity));u.mem_write(0x60011300,struct.pack('>6f',0,0,0,*c.normal))
  packet=bytearray(88);struct.pack_into('>3ff',packet,16,*c.normal,c.penetration);struct.pack_into('>I',packet,64,c.material);u.mem_write(0x60015000,bytes(packet));u.mem_write(0x60015100,struct.pack('>3f',*c.point));u.mem_write(0x60015200,bytes(0x50));u.mem_write(0x60015248,struct.pack('>I',0x87654321))
  u.mem_write(0x7000f000,bytes(4096))
  for i,v in [(1,0x7000ff00),(3,self.OWNER),(4,0x60015000),(5,0x60015100),(6,0x60015200)]:u.reg_write(r.UC_PPC_REG_0+i,v)
  u.reg_write(r.UC_PPC_REG_LR,0x6000fff0);u.emu_start(0x80238420,0x6000fff0,count=200000,timeout=1000000)
  if u.reg_read(r.UC_PPC_REG_PC)!=0x6000fff0:raise ValueError('contact budget')
  out=bytes(u.mem_read(0x60014000,0xb0));return dict(position=struct.unpack_from('>3f',out,0x10),velocity=struct.unpack_from('>3f',out,0x20),angular=struct.unpack_from('>3f',out,0x30),flags=struct.unpack_from('>H',out,0x1c)[0],event=self.event)
def main():
 ap=argparse.ArgumentParser();ap.add_argument('--dol',type=Path,required=True);ap.add_argument('--dolphin-reference',type=Path,required=True);ap.add_argument('--cases',type=int,default=100);ap.add_argument('--output',type=Path,required=True);a=ap.parse_args()
 with tempfile.TemporaryDirectory() as t,DolphinFrsqrteReference(a.dolphin_reference) as est:
  so=Path(t)/'wall.so';files=['mw_body_world','mw_vehicle_world','mw_vehicle_world_intersection','mw_body_collision_shapes','mw_body_collision_response','mw_body_collision','mw_gekko_math'];subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-ffp-contract=off','-shared','-fPIC','-Iinclude',*[f'source_bmw/{x}.c'for x in files],'-lm','-o',str(so)],cwd=ROOT,check=True);lib=C.CDLL(str(so));lib.mw_body_world_wall.argtypes=[C.POINTER(State),C.c_float,C.POINTER(Spec),C.c_bool,C.c_void_p,C.POINTER(Contact),C.c_float,C.c_uint32,C.c_uint32,C.POINTER(Event)]
  raw=a.dol.read_bytes();ref=Ref(raw,est);core=OriginalBodyCoreReference(raw,est);rng=random.Random(0x237ca4);errors=[];hits=0
  for i in range(a.cases):
   b=make_state(rng,i);b.status=0;b.flags=0x440;s=Spec();s.scale[:]=(3,1.5,3,0);s.wall_e[:]=(rng.random(),rng.random(),rng.random(),0);s.wall_f[:]=(.55,.3);mass=C.c_float(1300).value;b.inverse_mass=1/mass
   c=Contact();c.point[:]=[b.position[k]+rng.uniform(-2,2)for k in range(3)];c.normal[:]=[rng.uniform(-1,1)for _ in range(3)];c.penetration=rng.choice([-.1,0,.03,.3]);c.material=0xcafef00d;player=bool(i%2);surface=C.c_float(rng.uniform(.3,1.3)).value;forward=(C.c_float*3)(*b.orientation[8:11]);post=[C.c_float(b.position[k]+C.c_float(c.normal[k]*c.penetration).value).value if c.penetration>0 else b.position[k]for k in range(3)]
   # Actual source Moment constructor via independently bounded original core.
   moment=bytes.fromhex(core.contact(mass=mass,inertia=list(b.inertia),cg=list(b.local_cg),velocity=list(b.velocity),angular=list(b.angular_velocity),position=post,orientation=list(b.orientation),point=list(c.point),normal=list(c.normal),friction=[.3,.55])['before'])
   expected=ref.run(b,s,c,player,forward,mass,surface,moment);actual=State.from_buffer_copy(bytes(b));event=Event();result=lib.mw_body_world_wall(C.byref(actual),mass,C.byref(s),player,forward,C.byref(c),surface,0x12345678,0x87654321,C.byref(event));hits+=result==1
   mismatches=[]
   for name,expected_name in [('position','position'),('velocity','velocity'),('angular_velocity','angular')]:
    if struct.pack('>3f',*getattr(actual,name))!=struct.pack('>3f',*expected[expected_name]):mismatches.append(name)
   if actual.flags!=expected['flags']:mismatches.append('flags')
   if (result==1)!=(expected['event']is not None):mismatches.append('event_presence')
   if expected['event']:
    eb=expected['event'];words=[C.c_uint32.from_buffer_copy(bytes(event)[k:k+4]).value for k in range(0,128,4)];ew=list(struct.unpack('>32I',eb));bad=[k for k,(x,y)in enumerate(zip(words,ew))if x!=y]
    if bad:mismatches.append(['event_words',bad])
   if mismatches:errors.append(dict(case=i,mismatches=mismatches,velocity=[list(actual.velocity),expected['velocity']],event_actual=bytes(event).hex(),event_expected=expected['event'].hex()if expected['event']else None))
  report=dict(cases=a.cases,events=hits,mismatches=len(errors),first=errors[:2],scope='Original OnWCollide, ResolveWorldCollision, RBVehicleModifyCollision, React16 unchanged code; explicit Moment producer, actual Attrib friction pair length2, actual resolved surface coefficient and entityhandle boundaries. Bounded Gekko excludes FPSCR/subnormal and exact FMA ties.')
  a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report));
  if errors:raise SystemExit(1)
if __name__=='__main__':main()
