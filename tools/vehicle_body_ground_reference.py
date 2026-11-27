#!/usr/bin/env python3
"""Unchanged original ordered ResolveGroundCollision differential comparison.
Packet production and surface ownership are explicit source-input boundaries.
No original executable bytes or tables are copied into generated project code.
"""
import argparse,ctypes as C,json,random,struct,subprocess,tempfile
from pathlib import Path
from vehicle_body_world_reference import Spec,Event,ROOT
from vehicle_rigid_body_reference import State,make_state
from world_collision_response_reference import OriginalBodyCoreReference
from vehicle_dolphin_frsqrte import DolphinFrsqrteReference
from map_recovery_contact_reference import OriginalContactReference
class Packet(C.Structure):
 _fields_=[('lever',C.c_float*3),('body_surface',C.c_uint32),('normal',C.c_float*3),('penetration',C.c_float),('arm',C.c_float*3),('surface',C.c_uint32)]
class Contact(C.Structure):
 _fields_=[('packet',Packet),('friction',C.c_float)]
class Result(C.Structure):
 _fields_=[('event',Event),('selected',C.c_size_t)]
class Ref(OriginalContactReference):
 def __init__(self,raw,est):
  super().__init__(raw,est);self.extra_allowed+=((0x80235aa8,0x80235ff8),(0x80083c74,0x80084690),(0x80083680,0x800837d0),(0x80193088,0x801930a8),(0x801930e8,0x8019310c),(0x801931c0,0x80193200),(0x801933d8,0x80193458),(0x801935a4,0x801935e8))
 def _hook(self,u,pc,size,data):
  r=self.reg
  if pc in (0x80235b00,0x80235b2c,0x80235b54):
   u.reg_write(r.UC_PPC_REG_3,2);u.reg_write(r.UC_PPC_REG_PC,pc+4);return
  if pc==0x80235c18:
   u.mem_write(u.reg_read(r.UC_PPC_REG_3),self.moment);u.reg_write(r.UC_PPC_REG_PC,pc+4);return
  if pc==0x80235c24:
   index=(u.reg_read(r.UC_PPC_REG_28)-0x60015000)//48;self.seen.append(index);address=u.reg_read(r.UC_PPC_REG_3)
   u.mem_write(address,struct.pack('>3I',0,self.contacts[index].packet.surface,0x60018000));u.mem_write(0x600180e0,struct.pack('>f',self.contacts[index].friction));u.reg_write(r.UC_PPC_REG_PC,pc+4);return
  if pc==0x6000a000:
   u.reg_write(r.UC_PPC_REG_3,0x60019000);u.reg_write(r.UC_PPC_REG_PC,u.reg_read(r.UC_PPC_REG_LR));return
  if pc==0x80235f6c:
   self.event=bytes(u.mem_read(u.reg_read(r.UC_PPC_REG_1)+0x1e8,128));u.reg_write(r.UC_PPC_REG_3,0x6001a000);u.reg_write(r.UC_PPC_REG_PC,pc+4);return
  if pc in (0x80235f74,0x80235fb0,0x80235fc0):u.reg_write(r.UC_PPC_REG_PC,pc+4);return
  super()._hook(u,pc,size,data)
 def run(self,b,s,contacts,mass,moment):
  self.pair1={};self.instructions=0;self.contacts=contacts;self.moment=moment;self.event=None;self.seen=[];u=self.u;r=self.reg
  owner=bytearray(0x140);struct.pack_into('>I',owner,0x50,0x60012200);struct.pack_into('>I',owner,0x88,0x60012400);struct.pack_into('>I',owner,0x94,0x60011400);u.mem_write(0x60001000,bytes(owner));u.mem_write(0x60012400,struct.pack('>I',0x60014000))
  vtable=bytearray(0x160);struct.pack_into('>I',vtable,0x14,0x6000a000);u.mem_write(0x60012200,bytes(vtable));u.mem_write(0x60019000,struct.pack('>3I',0,0,0x12345678))
  body=bytearray(0xb0)
  for name,at in [('position',0x10),('velocity',0x20),('angular_velocity',0x30),('orientation',0x70)]:struct.pack_into('>'+str(len(getattr(b,name)))+'f',body,at,*getattr(b,name))
  struct.pack_into('>f',body,0x2c,mass);struct.pack_into('>H',body,0x1c,b.flags);u.mem_write(0x60014000,bytes(body))
  spec=bytearray(0x110);struct.pack_into('>3f',spec,0x40,*s.ground_e[:3]);struct.pack_into('>3f',spec,0x80,*s.ground_scale[:3]);struct.pack_into('>2f',spec,0xe8,*s.ground_f);u.mem_write(0x60011400,bytes(spec));u.mem_write(0x60018000,bytes(0xf0))
  for i,c in enumerate(contacts):
   p=c.packet;u.mem_write(0x60015000+48*i,struct.pack('>3fI4f3fI',*p.lever,p.body_surface,*p.normal,p.penetration,*p.arm,p.surface))
  u.mem_write(0x7000f000,bytes(4096))
  for i,v in [(1,0x7000ff00),(3,0x60001000),(4,0x60015000),(5,len(contacts))]:u.reg_write(r.UC_PPC_REG_0+i,v)
  u.reg_write(r.UC_PPC_REG_LR,0x6000fff0);u.emu_start(0x80235aa8,0x6000fff0,count=300000,timeout=2000000)
  if u.reg_read(r.UC_PPC_REG_PC)!=0x6000fff0:raise ValueError('ground budget')
  out=bytes(u.mem_read(0x60014000,0xb0));return dict(position=struct.unpack_from('>3f',out,0x10),velocity=struct.unpack_from('>3f',out,0x20),angular=struct.unpack_from('>3f',out,0x30),flags=struct.unpack_from('>H',out,0x1c)[0],event=self.event,selected=self.seen[-1]if self.event else None,queried=len(self.seen))
def main():
 ap=argparse.ArgumentParser();ap.add_argument('--dol',type=Path,required=True);ap.add_argument('--dolphin-reference',type=Path,required=True);ap.add_argument('--cases',type=int,default=256);ap.add_argument('--attributes',type=Path);ap.add_argument('--body-spec-directory',type=Path);ap.add_argument('--output',type=Path,required=True);a=ap.parse_args()
 with tempfile.TemporaryDirectory()as t,DolphinFrsqrteReference(a.dolphin_reference)as est:
  so=Path(t)/'ground.so';files=['mw_vehicle_body_spec','mw_body_world','mw_vehicle_world','mw_vehicle_world_intersection','mw_body_collision_shapes','mw_body_collision_response','mw_body_collision','mw_gekko_math'];subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-ffp-contract=off','-shared','-fPIC','-Iinclude',*[f'source_bmw/{x}.c'for x in files],'-lm','-o',str(so)],cwd=ROOT,check=True);lib=C.CDLL(str(so));lib.mw_body_world_ground.argtypes=[C.POINTER(State),C.c_float,C.POINTER(Spec),C.POINTER(Contact),C.c_size_t,C.c_uint32,C.POINTER(Result)]
  surfaces=[];spec_files=sorted(a.body_spec_directory.glob('*.nbs'))if a.body_spec_directory else []
  if a.attributes:
   from vehicle_attributes import VehicleAttributes
   from vehicle_vlt_hash import vlt_hash
   from vehicle_verify_original import ATTR_SHA
   import hashlib
   attr=a.attributes.read_bytes()
   if hashlib.sha256(attr).hexdigest()!=ATTR_SHA:raise ValueError('Unknown attribute source')
   db=VehicleAttributes(attr);surfaces=[(key,db.field_value(row,'GROUND_FRICTION')['value'])for(kind,key),row in db.collections.items()if kind==vlt_hash('simsurface')]
  lib.mw_vehicle_body_spec_open.argtypes=[C.POINTER(Spec),C.c_void_p,C.c_size_t];lib.mw_vehicle_body_spec_open.restype=C.c_bool
  raw=a.dol.read_bytes();ref=Ref(raw,est);core=OriginalBodyCoreReference(raw,est);rng=random.Random(0x235aa8);errors=[];hits=0;queries=0;selected={}
  for i in range(a.cases):
   b=make_state(rng,i);b.status=0;b.flags=0x440;s=Spec();s.ground_scale[:]=(rng.uniform(.4,3),rng.uniform(.4,3),rng.uniform(.4,3),0);s.ground_e[:]=(rng.random(),rng.random(),rng.random(),0);s.ground_f[:]=(rng.uniform(.2,.8),rng.uniform(.1,.9));mass=C.c_float(rng.uniform(500,4000)).value;b.inverse_mass=1/mass
   if spec_files and i%2==0:
    source=spec_files[(i//2)%len(spec_files)].read_bytes();buf=C.create_string_buffer(source);assert lib.mw_vehicle_body_spec_open(C.byref(s),buf,len(source))
   contacts=(Contact*rng.choice([0,1,2,4,8]))()
   for j,c in enumerate(contacts):
    p=c.packet;p.lever[:]=[rng.uniform(-2,2)for _ in range(3)];p.normal[:]=[rng.uniform(-1,1)for _ in range(3)];p.arm[:]=[rng.uniform(-2,2)for _ in range(3)];p.penetration=rng.choice([-.1,0,.03,.3]);p.body_surface=0x34567000+j;p.surface=0xcafef000+j;c.friction=rng.uniform(.2,1.3)
    if surfaces and i%2==0:p.surface,c.friction=surfaces[(i+j)%len(surfaces)];p.body_surface=s.base
   moment=bytes.fromhex(core.contact(mass=mass,inertia=list(b.inertia),cg=list(b.local_cg),velocity=list(b.velocity),angular=list(b.angular_velocity),position=list(b.position),orientation=list(b.orientation),point=list(b.position),normal=[0,1,0],friction=[.3,.55])['before'])
   expected=ref.run(b,s,contacts,mass,moment);actual=State.from_buffer_copy(bytes(b));result=Result();rc=lib.mw_body_world_ground(C.byref(actual),mass,C.byref(s),contacts,len(contacts),0x12345678,C.byref(result));hits+=rc==1;queries+=expected['queried'];selected[str(expected['selected'])]=selected.get(str(expected['selected']),0)+1
   bad=[]
   for name,en in [('position','position'),('velocity','velocity'),('angular_velocity','angular')]:
    if struct.pack('>3f',*getattr(actual,name))!=struct.pack('>3f',*expected[en]):bad.append(name)
   if actual.flags!=expected['flags']:bad.append('flags')
   if (rc==1)!=(expected['event']is not None):bad.append('event_presence')
   if (result.selected if rc else None)!=expected['selected']:bad.append('selected_packet')
   if expected['event']:
    words=[C.c_uint32.from_buffer_copy(bytes(result.event)[k:k+4]).value for k in range(0,128,4)];ew=list(struct.unpack('>32I',expected['event']));indices=[k for k,(x,y)in enumerate(zip(words,ew))if x!=y]
    if indices:bad.append(['event_words',indices])
   if bad:errors.append(dict(case=i,bad=bad,event_actual=bytes(result.event).hex(),event_expected=expected['event'].hex()if expected['event']else None,velocity_actual=list(actual.velocity),velocity_expected=expected['velocity']))
  report=dict(cases=a.cases,source_body_profiles=len(spec_files),source_surfaces=len(surfaces),events=hits,source_packet_queries=queries,selected_packets=selected,mismatches=len(errors),first=errors[:2],scope='Full unchanged original ResolveGroundCollision80235AA8, React16 and vector/math leaves; independent original Moment constructor producer; explicit ordered actual-layout packet and resolved-surface GROUND_FRICTION inputs. Packet geometry production, world admission and collision event owner dispatch are not implemented here. Bounded Gekko excludes FPSCR/subnormal and exact FMA ties.')
  a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
  if errors:raise SystemExit(1)
if __name__=='__main__':main()
