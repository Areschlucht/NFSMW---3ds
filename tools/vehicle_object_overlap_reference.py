#!/usr/bin/env python3
"""Actual BND primitive order + full unchanged source OnObjectOverlap pipeline.
Uses base RigidBody policy to isolate primitive ownership/traversal. RBVehicle
class modifier and normal AI reaction producer are separately original-verified.
"""
import argparse,ctypes as C,json,random,struct,subprocess,tempfile
from pathlib import Path
from vehicle_object_wrapper_reference import WrapperReference,Owner
from vehicle_object_resolve_reference import Resolved
from vehicle_object_react_reference import Ref,Moment,Plane,ROOT
from vehicle_rigid_body_reference import State,Parameters,make_state
from vehicle_body_world_reference import Spec
from vehicle_ground2d_reference import Geometry
from vehicle_dolphin_frsqrte import DolphinFrsqrteReference
class Actor(C.Structure):_fields_=[('geometry',C.POINTER(Geometry)),('previous',(C.c_float*3)*32),('prepared',C.c_bool)]
class Result(C.Structure):_fields_=[('tested',C.c_uint),('contacts',C.c_uint),('events',C.c_uint)]
class OverlapReference(WrapperReference):
 entry=0x802380f4
 def __init__(self,raw,est):
  super().__init__(raw,est);self.numeric=Ref(raw,est);self.u.mem_map(0x60060000,0x10000);self.extra_allowed+=((0x802380f4,0x802382ec),(0x80231f14,0x80232190),(0x80089314,0x8008a6ac),(0x801930a8,0x80193498),(0x80314950,0x803149e4),(0x80236030,0x80236084))
 def _hook(self,u,pc,size,data):
  r=self.reg
  if pc==0x80083988:
   owner=u.reg_read(r.UC_PPC_REG_4)-0x6c;k=int(owner==0x60005000);b=State.from_buffer_copy(bytes(self.bodies[k]));raw=bytes(u.mem_read(0x60004400+k*0x1000,0xc0));b.position[:]=struct.unpack_from('>3f',raw,0x10);b.velocity[:]=struct.unpack_from('>3f',raw,0x20);b.angular_velocity[:]=struct.unpack_from('>3f',raw,0x30);flags=struct.unpack_from('>H',raw,0x1c)[0];moment=bytearray(self.numeric.construct(b,self.masses[k]));struct.pack_into('>I',moment,200,int(bool(flags&2 or self.specs[k].immobile)));u.mem_write(u.reg_read(r.UC_PPC_REG_3),bytes(moment));u.reg_write(r.UC_PPC_REG_PC,u.reg_read(r.UC_PPC_REG_LR));return
  if pc==0x80238268:self.tested+=1
  if pc==0x80236d10:self.contacts+=1
  if pc==0x801d5d24:self.events.append(bytes(u.mem_read(u.reg_read(r.UC_PPC_REG_4),128)))
  super()._hook(u,pc,size,data)
 def setup_full(self):
  super().setup_full();u=self.u;u.mem_write(0x60008400+0x98,struct.pack('>II',0,0x80236030))
  for k,(body,old,geometry,actor)in enumerate(zip(self.bodies,self.old,self.geometries,self.actors)):
   owner=0x60004000+k*0x1000;data=0x60004400+k*0x1000;u.mem_write(data,struct.pack('>4f',*body.quaternion));head=owner+0x120;count=geometry.shape_count;start=0x60060000+k*0x4000;u.mem_write(head,struct.pack('>2IfI',start if count else head,start+(count-1)*128 if count else head,geometry.radius,count))
   olddata=bytearray(176);struct.pack_into('>4f',olddata,0,*old.quaternion);struct.pack_into('>3f',olddata,16,*old.position);struct.pack_into('>16f',olddata,112,*old.orientation);u.mem_write(0x60006500,bytes(olddata))
   for i,p in enumerate(geometry.shapes[:count]):
    at=start+i*128;raw=bytearray(76);struct.pack_into('>2I',raw,0,start+(i+1)*128 if i+1<count else head,start+(i-1)*128 if i else head);struct.pack_into('>4f',raw,8,*p.q);struct.pack_into('>3fI3f',raw,24,*p.half,p.kind,*p.center);struct.pack_into('>3I',raw,52,p.token,0,0);struct.pack_into('>2I',raw,68,p.flags,p.material);u.mem_write(at,bytes(raw));self.call(0x80231f14,[at,0x60006500]);previous=bytes(u.mem_read(at+56,12))
    if previous!=struct.pack('>3f',*actor.previous[i]):raise ValueError(('Full actor Prepare differs',k,i))
 def overlap(self,bodies,old,masses,types,specs,detaches,geometries,actors):
  self.bodies=bodies;self.old=old;self.masses=masses;self.geometries=geometries;self.actors=actors;self.tested=self.contacts=0;self.events=[]
  p=Plane();moments=[Moment(),Moment()];ret,states,_=self.full(bodies,masses,types,moments,specs,detaches,p,0,False);return states,self.tested,self.contacts,self.events

def main():
 ap=argparse.ArgumentParser();ap.add_argument('--dol',type=Path,required=True);ap.add_argument('--dolphin-reference',type=Path,required=True);ap.add_argument('--roster',type=Path,required=True);ap.add_argument('--specs',type=Path,required=True);ap.add_argument('--attributes',type=Path,required=True);ap.add_argument('--cases',type=int,default=128);ap.add_argument('--output',type=Path,required=True);args=ap.parse_args()
 from vehicle_attributes import VehicleAttributes
 from vehicle_vlt_hash import vlt_hash
 db=VehicleAttributes(args.attributes.read_bytes());surfaces={key:db.field_value(row,'GROUND_FRICTION')['value']for(cls,key),row in db.collections.items()if cls==vlt_hash('simsurface')};lookup_type=C.CFUNCTYPE(C.c_bool,C.c_void_p,C.c_uint32,C.POINTER(C.c_uint32),C.POINTER(C.c_float))
 @lookup_type
 def lookup(ctx,key,resolved,value):resolved[0]=key if key in surfaces else 0x5a0a54bd;value[0]=surfaces[resolved[0]];return True
 with tempfile.TemporaryDirectory()as t,DolphinFrsqrteReference(args.dolphin_reference)as est:
  so=Path(t)/'overlap.so';files=['mw_body_object_collision','mw_body_object_react','mw_body_object_resolve','mw_body_object_modifier','mw_body_object_overlap','mw_body_object_geometry','mw_vehicle_body_spec','mw_original_rigid_body','mw_body_ground2d','mw_body_world','mw_wheel_world','mw_vehicle_world','mw_vehicle_world_intersection','mw_body_collision_shapes','mw_body_collision_response','mw_body_collision','mw_gekko_math','world_collision_query','mw_physics_contact_frame'];subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-ffp-contract=off','-shared','-fPIC','-Iinclude',*[f'source_bmw/{f}.c'for f in files],'-lm','-o',str(so)],cwd=ROOT,check=True);lib=C.CDLL(str(so));lib.mw_vehicle_body_spec_open.argtypes=[C.POINTER(Spec),C.c_void_p,C.c_size_t];lib.mw_body_ground_geometry_open.argtypes=[C.POINTER(Geometry),C.c_void_p,C.c_size_t,C.c_uint32,C.c_void_p,lookup_type,C.c_void_p];lib.mw_body_object_actor_bind.argtypes=[C.POINTER(Actor),C.POINTER(Geometry)];lib.mw_body_object_actor_prepare.argtypes=[C.POINTER(Actor),C.POINTER(State)];lib.mw_original_rigid_body_parameters.argtypes=[C.c_float,C.POINTER(C.c_int16),C.POINTER(C.c_float),C.POINTER(Parameters)];fn=lib.mw_body_object_overlap;fn.argtypes=[C.POINTER(Owner),C.POINTER(Actor),C.POINTER(Owner),C.POINTER(Actor),C.c_float,C.POINTER(Resolved),C.c_size_t,C.POINTER(Result)];profiles=[]
  for path in sorted(args.roster.glob('*.bnd')):
   sp=args.specs/(path.stem+'.nbs');jp=args.roster/(path.stem+'.json')
   if not sp.exists()or not jp.exists():continue
   s=Spec();raw=sp.read_bytes();buf=C.create_string_buffer(raw);assert lib.mw_vehicle_body_spec_open(C.byref(s),buf,len(raw));g=Geometry();raw=path.read_bytes();buf=C.create_string_buffer(raw);assert lib.mw_body_ground_geometry_open(C.byref(g),buf,len(raw),struct.unpack_from('<I',raw)[0],s.pad,lookup,None)==0;body=json.loads(jp.read_text())['body'];params=Parameters();assert lib.mw_original_rigid_body_parameters(body['mass']['value'],(C.c_int16*3)(*body['physical_halfextent_mm']),(C.c_float*3)(*body['tensor_scale']['value'][:3]),C.byref(params));profiles.append((path.stem,s,g,params))
  ref=OverlapReference(args.dol.read_bytes(),est);rng=random.Random(0x2380f4);errors=[];total_events=total_contacts=total_pairs=0
  for case in range(args.cases):
   bodies=[];old=[];masses=[];types=[];specs=[];geometries=[];actors=[];owners=[];names=[]
   for k in range(2):
    name,s,g,params=profiles[(case*(7 if k else 1)+k)%len(profiles)];b=make_state(rng,case*2+k);b.inertia[:]=params.inertia;b.local_cg[:]=s.cg[:3];b.velocity[:]=[rng.uniform(-30,30)for _ in range(3)];b.angular_velocity[:]=[rng.uniform(-2,2)for _ in range(3)];b.position[:]=[rng.uniform(-2,2)for _ in range(3)];b.status=0;b.flags=rng.choice([0,0,0x100,0x80]);previous=State.from_buffer_copy(bytes(b));previous.position[:]=[b.position[j]-b.velocity[j]/60 for j in range(3)];actor=Actor();assert lib.mw_body_object_actor_bind(C.byref(actor),C.byref(g));assert lib.mw_body_object_actor_prepare(C.byref(actor),C.byref(previous));bodies.append(b);old.append(previous);masses.append(params.mass);types.append(1);specs.append(s);geometries.append(g);actors.append(actor);names.append(name);owners.append(Owner(C.pointer(b),C.pointer(s),None,params.mass,0,0,1,0xabc001+k,0,0,True))
   expected,tested,contacts,events=ref.overlap(bodies,old,masses,types,specs,[0,0],geometries,actors);scratch=(Resolved*1024)();result=Result();rc=fn(C.byref(owners[0]),C.byref(actors[0]),C.byref(owners[1]),C.byref(actors[1]),.25,scratch,len(scratch),C.byref(result));total_events+=result.events;total_contacts+=result.contacts;total_pairs+=result.tested;bad=[]
   if rc:bad.append(['rc',rc])
   if(result.tested,result.contacts,result.events)!=(tested,contacts,len(events)):bad.append(['counts',[result.tested,result.contacts,result.events],[tested,contacts,len(events)]])
   for k,b in enumerate(bodies):
    actual=tuple(struct.pack('>3f',*x)for x in [b.position,b.velocity,b.angular_velocity])+(b.status,b.flags)
    if actual!=expected[k]:bad.append(['body',k,[j for j in range(5)if actual[j]!=expected[k][j]]])
   for k,(actual,expected_event)in enumerate(zip(scratch[:result.events],events)):
    raw=struct.pack('>32I',*struct.unpack('=32I',bytes(actual.event)));e=bytearray(expected_event);struct.pack_into('>I',e,28,struct.unpack_from('>I',e,28)[0]&0xff000000)
    if raw!=e:bad.append(['event',k,[j//4 for j in range(0,128,4)if raw[j:j+4]!=e[j:j+4]]])
   if bad:errors.append(dict(case=case,profiles=names,bad=bad))
  report=dict(cases=args.cases,actual_profiles=len(profiles),primitive_pairs=total_pairs,contacts=total_contacts,events=total_events,mismatches=len(errors),first=errors[:3],scope='Unchanged full OnObjectOverlap802380F4 +ResolveObjectCollision80236D10 and complete source response, actual48 BND/NBS/material/mass/inertia profiles, full source Primitive.Prepare/SetCollision/order/flags/outputalias and both body/queue results. Base-class policy isolates traversal; vehicle modifier separately source-verified. Numeric Moment constructor is independent unchanged-source boundary. Real batch lifecycle/event consumers and WGrid dynamic OBB remain separate.')
  args.output.parent.mkdir(parents=True,exist_ok=True);args.output.write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
  if errors:raise SystemExit(1)
if __name__=='__main__':main()
