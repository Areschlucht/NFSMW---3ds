#!/usr/bin/env python3
"""Original complete 2D instance-contact producer against original map triangles.
The actual ordered primitive/mesh views, owner WWorldPos and collider triangles
are explicit interface inputs. No flat plane or viewer mesh is substituted.
"""
import argparse,ctypes as C,json,math,random,struct,subprocess,tempfile
from pathlib import Path
from source_wheel_world_reference import OriginalWheelWorldReference
from verify_source_wheel_world import Face,Position,face_raw,pos_raw,face_open,instances,Entry,List
from vehicle_rigid_body_reference import State,make_state
from vehicle_body_ground_reference import Packet,Result,Spec,Contact
from vehicle_dolphin_frsqrte import DolphinFrsqrteReference
from world_collision_response_reference import OriginalBodyCoreReference
ROOT=Path(__file__).resolve().parents[1]
class Shape(C.Structure):
 _fields_=[('q',C.c_float*4),('center',C.c_float*3),('half',C.c_float*3),('radius',C.c_float),('material',C.c_uint32),('token',C.c_uint32),('source_flags',C.c_uint16),('flags',C.c_uint16),('bound',C.c_uint16),('kind',C.c_uint8)]
class Mesh(C.Structure):
 _fields_=[('vertices',C.POINTER(C.c_float*4)),('count',C.c_size_t),('material',C.c_uint32),('flags',C.c_uint16)]
class Geometry(C.Structure):
 _fields_=[('shapes',Shape*32),('meshes',Mesh*16),('vertices',((C.c_float*4)*16)*16),('tokens',C.c_uint32*16),('model',C.c_uint32),('shape_count',C.c_uint),('mesh_count',C.c_uint),('radius',C.c_float)]
class Input(C.Structure):
 _fields_=[('shapes',C.POINTER(Shape)),('shape_count',C.c_size_t),('meshes',C.POINTER(Mesh)),('mesh_count',C.c_size_t),('dimension',C.c_float*3),('plane',C.c_float*4),('position',Position),('triangles',C.POINTER(Face)),('triangle_count',C.c_size_t),('unknown',C.c_uint32),('seconds',C.c_float),('geometry_order',C.c_bool),('cache_order',C.c_bool)]
class Produced(C.Structure):
 _fields_=[('packets',Packet*16),('normal',C.c_float*3),('distance',C.c_float),('last_position',Position),('last_plane',C.c_float*4),('count',C.c_uint),('queries',C.c_uint)]
def packet_raw(p):return struct.pack('>3fI4f3fI',*p.lever,p.body_surface,*p.normal,p.penetration,*p.arm,p.surface)
class Ref(OriginalWheelWorldReference):
 OWNER=0x60007000;BODY=0x60008000
 def __init__(self,raw,est):
  super().__init__(raw,est);self.extra_allowed+=((0x802360b8,0x80236954),(0x801933d8,0x801933f0),(0x8019321c,0x80193250),(0x801932e0,0x80193334),(0x801934ec,0x801935a4),(0x802648e8,0x80264994),(0x80263bcc,0x802648e8))
 def _hook(self,u,pc,size,data):
  r=self.reg
  if pc==0x6000a800:
   u.reg_write(r.UC_PPC_REG_3,0x60009000);u.reg_write(r.UC_PPC_REG_PC,u.reg_read(r.UC_PPC_REG_LR));return
  if pc in (0x802365f0,0x802367e0):
   point=u.reg_read(r.UC_PPC_REG_4);self.queries.append((struct.unpack('>3f',u.mem_read(point,12)),struct.unpack('>f',u.mem_read(u.reg_read(r.UC_PPC_REG_3)+52,4))[0]))
  if pc==0x802368f4:
   n=u.reg_read(r.UC_PPC_REG_5);self.packets=bytes(u.mem_read(u.reg_read(r.UC_PPC_REG_4),n*48));u.reg_write(r.UC_PPC_REG_PC,pc+4);return
  super()._hook(u,pc,size,data)
 def produce(self,b,inp,triangles):
  self._triangles(triangles);u=self.u;r=self.reg;owner=bytearray(0x140);body=bytearray(0xb0);self.queries=[];self.packets=b''
  struct.pack_into('>I',owner,0x88,0x60008200);u.mem_write(0x60008200,struct.pack('>I',self.BODY));struct.pack_into('>I',owner,0x38,0x6000a000);struct.pack_into('>I',owner,0xfc,0x60002000)
  struct.pack_into('>4f',owner,0xe0,*inp.plane);struct.pack_into('>3f',owner,0xf0,*inp.dimension);struct.pack_into('>3f',owner,0x100,*b.local_cg)
  for name,at in [('position',0x10),('velocity',0x20),('angular_velocity',0x30),('orientation',0x70)]:struct.pack_into('>'+str(len(getattr(b,name)))+'f',body,at,*getattr(b,name))
  struct.pack_into('>H',body,0x1c,b.flags);u.mem_write(self.BODY,bytes(body));u.mem_write(0x60009000,pos_raw(inp.position))
  u.mem_write(0x6000a000,struct.pack('>2I',0,0x6000a100));v=bytearray(0xb0);struct.pack_into('>I',v,0x9c,0x6000a800);u.mem_write(0x6000a100,bytes(v))
  struct.pack_into('>I',owner,0x120,0x6000b000 if inp.shape_count else self.OWNER+0x120)
  for i in range(inp.shape_count):
   p=inp.shapes[i];node=bytearray(76);struct.pack_into('>I',node,0,0x6000b000+(i+1)*128 if i+1<inp.shape_count else self.OWNER+0x120);struct.pack_into('>4f',node,8,*p.q);struct.pack_into('>3f',node,24,*p.half);struct.pack_into('>I',node,36,p.kind);struct.pack_into('>3f',node,40,*p.center);struct.pack_into('>2I',node,68,p.flags,p.material);u.mem_write(0x6000b000+i*128,bytes(node))
  struct.pack_into('>I',owner,0x130,0x6000d000 if inp.mesh_count else self.OWNER+0x130)
  for i in range(inp.mesh_count):
   m=inp.meshes[i];node=struct.pack('>3I2HI',0x6000d000+(i+1)*32 if i+1<inp.mesh_count else self.OWNER+0x130,0,0x60020000+i*1024,m.count,m.flags,m.material);u.mem_write(0x6000d000+i*32,node)
   for j in range(m.count):u.mem_write(0x60020000+i*1024+j*16,struct.pack('>4f',*m.vertices[j]))
  u.mem_write(self.OWNER,bytes(owner));u.mem_write(0x80496a68,struct.pack('>I',inp.unknown));self.putfloating(1,inp.seconds)
  self._run(0x802360b8,0x6000fff0,[(r.UC_PPC_REG_3,self.OWNER)])
  sp=0x7000f000-0x580
  return dict(packets=self.packets,count=u.mem_read(self.BODY+0x5c,1)[0],position=struct.unpack('>3f',u.mem_read(self.BODY+0x10,12)),queries=self.queries,last_position=bytes(u.mem_read(sp+0x28,60)),last_plane=bytes(u.mem_read(sp+0x68,16)),correction=bytes(u.mem_read(sp+8,16)))
class ListRef(OriginalWheelWorldReference):
 def __init__(self,raw,est):
  super().__init__(raw,est);self.extra_allowed+=((0x80231d6c,0x80231eec),(0x801933d8,0x801933f0))
 def _hook(self,u,pc,size,data):
  if pc==0x80231db0:
   pointer=0x60010000+self.allocations*128;self.allocations+=1;u.mem_write(pointer,bytes(128));u.reg_write(self.reg.UC_PPC_REG_3,pointer);u.reg_write(self.reg.UC_PPC_REG_PC,pc+4);return
  super()._hook(u,pc,size,data)
 def geometry(self,g):
  u=self.u;r=self.reg;self.allocations=0;owner=0x6000e000;u.mem_write(owner,struct.pack('>2IfI',owner,owner,0,0))
  for p in sorted(g.shapes[:g.shape_count],key=lambda p:p.bound):
   u.mem_write(0x6000e100,struct.pack('>3f',*p.half));u.mem_write(0x6000e200,struct.pack('>3f',*p.center));u.mem_write(0x6000e300,struct.pack('>2I',0,p.material));u.mem_write(0x6000e400,struct.pack('>4f',*p.q));u.mem_write(0x6000e500,struct.pack('>I',p.token))
   self._run(0x80231d6c,0x6000fff0,[(r.UC_PPC_REG_3,owner),(r.UC_PPC_REG_4,0x6000e100),(r.UC_PPC_REG_5,0x6000e200),(r.UC_PPC_REG_6,0x6000e300),(r.UC_PPC_REG_7,p.kind),(r.UC_PPC_REG_8,0x6000e400),(r.UC_PPC_REG_9,p.flags),(r.UC_PPC_REG_10,0x6000e500)])
  tokens=[];at=struct.unpack('>I',u.mem_read(owner,4))[0]
  while at!=owner:
   tokens.append(struct.unpack('>I',u.mem_read(at+52,4))[0]);at=struct.unpack('>I',u.mem_read(at,4))[0]
   if len(tokens)>32:raise ValueError('Original primitive list cycle')
  radius=struct.unpack('>f',u.mem_read(owner+8,4))[0];return tokens,radius

class FullRef(Ref):
 def _run(self,start,end,registers):
  u=self.u;u.mem_write(self.OWNER+0x94,struct.pack('>I',0x60011400));u.mem_write(self.OWNER+0x50,struct.pack('>I',0x60012200));spec=bytearray(0x110)
  struct.pack_into('>3f',spec,0x40,*self.spec.ground_e[:3]);struct.pack_into('>3f',spec,0x80,*self.spec.ground_scale[:3]);struct.pack_into('>2f',spec,0xe8,*self.spec.ground_f);u.mem_write(0x60011400,bytes(spec))
  vtable=bytearray(0x160);struct.pack_into('>I',vtable,0x14,0x6000a900);u.mem_write(0x60012200,bytes(vtable));u.mem_write(0x60019000,struct.pack('>3I',0,0,0x12345678));u.mem_write(self.BODY+0x2c,struct.pack('>f',self.mass));u.mem_write(0x60018000,bytes(0xf0));self.event=None;self.surface_reads=0
  self.extra_allowed+=((0x80235aa8,0x80235ff8),(0x80083c74,0x80084690),(0x80083680,0x800837d0),(0x80193088,0x801930a8),(0x801931c0,0x80193200))
  super()._run(start,end,registers)
 def _hook(self,u,pc,size,data):
  r=self.reg
  if pc==0x802368f4:
   n=u.reg_read(r.UC_PPC_REG_5);self.packets=bytes(u.mem_read(u.reg_read(r.UC_PPC_REG_4),n*48));return OriginalWheelWorldReference._hook(self,u,pc,size,data)
  if pc in (0x80235b00,0x80235b2c,0x80235b54):u.reg_write(r.UC_PPC_REG_3,2);u.reg_write(r.UC_PPC_REG_PC,pc+4);return
  if pc==0x80235c18:u.mem_write(u.reg_read(r.UC_PPC_REG_3),self.moment);u.reg_write(r.UC_PPC_REG_PC,pc+4);return
  if pc==0x80235c24:
   self.surface_reads+=1;requested=u.reg_read(r.UC_PPC_REG_4);key,friction=self.surface(requested);u.mem_write(u.reg_read(r.UC_PPC_REG_3),struct.pack('>3I',0,key,0x60018000));u.mem_write(0x600180e0,struct.pack('>f',friction));u.reg_write(r.UC_PPC_REG_PC,pc+4);return
  if pc==0x6000a900:u.reg_write(r.UC_PPC_REG_3,0x60019000);u.reg_write(r.UC_PPC_REG_PC,u.reg_read(r.UC_PPC_REG_LR));return
  if pc==0x80235f6c:self.event=bytes(u.mem_read(u.reg_read(r.UC_PPC_REG_1)+0x1e8,128));u.reg_write(r.UC_PPC_REG_3,0x6001a000);u.reg_write(r.UC_PPC_REG_PC,pc+4);return
  if pc in (0x80235f74,0x80235fb0,0x80235fc0):u.reg_write(r.UC_PPC_REG_PC,pc+4);return
  super()._hook(u,pc,size,data)
 def complete(self,b,inp,triangles,mass,spec,surface,moment):
  self.mass=mass;self.spec=spec;self.surface=surface;self.moment=moment
  result=super().produce(b,inp,triangles);u=self.u
  result.update(velocity=struct.unpack('>3f',u.mem_read(self.BODY+0x20,12)),angular=struct.unpack('>3f',u.mem_read(self.BODY+0x30,12)),event=self.event,surface_reads=self.surface_reads)
  return result

def open_shapes(raw):
 n=struct.unpack_from('<I',raw,4)[0];children=raw[16+22];first=struct.unpack_from('<h',raw,16+30)[0];out=[];meshes=[]
 at=16+n*48;mn=struct.unpack_from('<I',raw,at)[0];at+=16
 for _ in range(mn):
  count=struct.unpack_from('<I',raw,at)[0];verts=[struct.unpack_from('<4f',raw,at+16+j*16)for j in range(count)];meshes.append(verts);at+=16+16*count
 for j in range(children):
  k=first+j;p=raw[16+k*48:16+(k+1)*48];flags=struct.unpack_from('<H',p,14)[0]
  if flags&32:continue
  if flags&14 and flags&192:
   s=Shape();s.q[:]=[x/32767 for x in struct.unpack_from('<4h',p)];s.center[:]=[x*.001 for x in struct.unpack_from('<3h',p,8)];s.half[:]=[x*.001 for x in struct.unpack_from('<3h',p,16)];s.radius=struct.unpack_from('<f',p,32)[0];s.material,s.token=struct.unpack_from('<2I',p,36);s.source_flags=flags;s.flags=(8 if flags&1 else 0)|(4 if flags&8 else 0)|(1 if flags&2 else 0)|(2 if flags&4 else 0);s.kind=1 if flags&64 else 2;s.bound=k
   if s.kind==2:s.q[:]=(0,0,0,1);s.half[:]=(s.radius,)*3;s.flags|=16
   out.append(s)
 return (Shape*len(out))(*out),meshes

def main():
 ap=argparse.ArgumentParser();ap.add_argument('--dol',type=Path,required=True);ap.add_argument('--world',type=Path,required=True);ap.add_argument('--bounds',type=Path,required=True);ap.add_argument('--bounds-directory',type=Path);ap.add_argument('--attributes',type=Path);ap.add_argument('--body-spec-directory',type=Path);ap.add_argument('--dolphin-reference',type=Path,required=True);ap.add_argument('--cases',type=int,default=128);ap.add_argument('--output',type=Path,required=True);a=ap.parse_args()
 with tempfile.TemporaryDirectory()as t,DolphinFrsqrteReference(a.dolphin_reference)as estimate:
  files=['mw_vehicle_body_spec','mw_body_ground2d','mw_body_world','mw_wheel_world','mw_vehicle_world','mw_vehicle_world_intersection','mw_body_collision_shapes','mw_body_collision_response','mw_body_collision','mw_gekko_math','world_collision_query','mw_physics_contact_frame'];so=Path(t)/'ground2d.so';subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-ffp-contract=off','-shared','-fPIC','-Iinclude',*[f'source_bmw/{x}.c'for x in files],'-lm','-o',str(so)],cwd=ROOT,check=True);lib=C.CDLL(str(so));lib.mw_body_ground2d_produce.argtypes=[C.POINTER(State),C.POINTER(Input),C.POINTER(Produced)];lib.mw_body_ground2d_produce.restype=C.c_bool;lib.mw_wheel_world_build_triangles.argtypes=[C.POINTER(List),C.c_void_p,C.c_float,C.POINTER(Face),C.c_size_t,C.c_void_p]
  ref=Ref(a.dol.read_bytes(),estimate);full=FullRef(a.dol.read_bytes(),estimate);core=OriginalBodyCoreReference(a.dol.read_bytes(),estimate);source_surfaces={};spec_files=sorted(a.body_spec_directory.glob('*.nbs'))if a.body_spec_directory else []
  if a.attributes:
   from vehicle_attributes import VehicleAttributes
   from vehicle_vlt_hash import vlt_hash
   db=VehicleAttributes(a.attributes.read_bytes());source_surfaces={key:db.field_value(row,'GROUND_FRICTION')['value']for(kind,key),row in db.collections.items()if kind==vlt_hash('simsurface')}
  lookup_type=C.CFUNCTYPE(C.c_bool,C.c_void_p,C.c_uint32,C.POINTER(C.c_uint32),C.POINTER(C.c_float))
  lib.mw_body_ground2d_step.argtypes=[C.POINTER(State),C.c_float,C.POINTER(Spec),C.POINTER(Input),lookup_type,C.c_void_p,C.c_uint32,C.POINTER(Produced),C.POINTER(Result)];lib.mw_body_ground2d_step.restype=C.c_bool;lib.mw_vehicle_body_spec_open.argtypes=[C.POINTER(Spec),C.c_void_p,C.c_size_t];lib.mw_vehicle_body_spec_open.restype=C.c_bool
  def surface(key):return (key,source_surfaces[key])if key in source_surfaces else (0x5a0a54bd,source_surfaces[0x5a0a54bd])
  @lookup_type
  def lookup(context,key,resolved,value):lookup.reads+=1;resolved[0],value[0]=surface(key);return True
  complete_cases=complete_events=0;complete_errors=[];geometries={};geometry_profiles=0;list_reference=ListRef(a.dol.read_bytes(),estimate)
  lib.mw_body_ground_geometry_open.argtypes=[C.POINTER(Geometry),C.c_void_p,C.c_size_t,C.c_uint32,C.c_void_p,lookup_type,C.c_void_p]
  if source_surfaces and spec_files:
   paths=sorted(a.bounds_directory.glob('*.bnd'))if a.bounds_directory else [a.bounds]
   for path in paths:
    sp=a.body_spec_directory/(path.stem+'.nbs')
    if not sp.exists():continue
    bs=Spec();data=sp.read_bytes();buf=C.create_string_buffer(data);assert lib.mw_vehicle_body_spec_open(C.byref(bs),buf,len(data));raw=path.read_bytes();bound=C.create_string_buffer(raw);g=Geometry();lookup.reads=0;rc=lib.mw_body_ground_geometry_open(C.byref(g),bound,len(raw),struct.unpack_from('<I',raw)[0],bs.pad,lookup,None)
    if rc:raise ValueError(('source detailed geometry rejected',path.name,rc))
    tokens,radius=list_reference.geometry(g)
    if tokens!=[p.token for p in g.shapes[:g.shape_count]]or struct.pack('>f',radius)!=struct.pack('>f',g.radius):raise ValueError(('Original primitive order/radius mismatch',path.name,tokens,[p.token for p in g.shapes[:g.shape_count]],radius,g.radius))
    geometries[str(path)]=g;geometry_profiles+=1
  rng=random.Random(0x2360b8);all_instances=list(instances(a.world.read_bytes()));bounds_paths=sorted(a.bounds_directory.glob('*.bnd'))if a.bounds_directory else [a.bounds];profiles={str(p):open_shapes(p.read_bytes())for p in bounds_paths};errors=[];counts=0;queries=0;empty=0;executed=0
  for case in range(a.cases):
   shapes,meshverts=profiles[str(bounds_paths[case%len(bounds_paths)])];ci,asset=all_instances[(case*137)%len(all_instances)];point=[-x for x in struct.unpack_from('>3f',ci,48)];cib=C.create_string_buffer(ci);ab=C.create_string_buffer(asset);entry=Entry(C.addressof(cib),C.addressof(ab),len(asset));lst=List(C.pointer(entry),1,True);faces=(Face*8192)();nf=C.c_size_t();rc=lib.mw_wheel_world_build_triangles(C.byref(lst),(C.c_float*3)(*point),20,faces,len(faces),C.byref(nf))
   if rc:raise ValueError(('world cache',rc))
   if not nf.value:continue
   face=faces[(case*11)%nf.value];p=[sum(v[k]for v in (face.a,face.b,face.c))/3 for k in range(3)];p[1]+=rng.uniform(-.5,2)
   b=make_state(rng,case);b.position[:]=p;b.velocity[:]=[rng.uniform(-50,50),rng.uniform(-8,8),rng.uniform(-50,50)];b.angular_velocity[:]=[rng.uniform(-2,2)for _ in range(3)];b.local_cg[:]=(.02,.6,.03)
   if case%4==1 and len(shapes):
    shapes=(Shape*len(shapes)).from_buffer_copy(bytes(shapes));shapes[0].flags=4;shapes[0].kind=1
   inp=Input();inp.shapes=shapes;inp.shape_count=len(shapes);inp.dimension[:]=(1,.7,2.4);inp.plane[:]=(0,1,0,0);inp.triangles=faces;inp.triangle_count=nf.value;inp.unknown=0x5a0a54bd;inp.seconds=1/60;inp.geometry_order=inp.cache_order=True
   # Actual mesh point clouds stay source-local. Source runtime mesh activation
   # is an explicit input; test views exercise both enabled and disabled lists.
   owned=[((C.c_float*4)*len(v))(*[(C.c_float*4)(*p)for p in v])for v in meshverts if len(v)<=16]
   meshes=(Mesh*len(owned))(*[Mesh(v,len(v),0x12345678,case%3==0)for v in owned]);inp.meshes=meshes;inp.mesh_count=len(meshes)
   ground_geometry=geometries.get(str(bounds_paths[case%len(bounds_paths)]))
   if ground_geometry is not None and case%4!=1:
    inp.shapes=ground_geometry.shapes;inp.shape_count=ground_geometry.shape_count;inp.meshes=ground_geometry.meshes;inp.mesh_count=ground_geometry.mesh_count
   triangles=b''.join(face_raw(faces[i])for i in range(nf.value));expected=ref.produce(b,inp,triangles);out=Produced();ok=lib.mw_body_ground2d_produce(C.byref(b),C.byref(inp),C.byref(out));executed+=1
   bad=[]
   if not ok:bad.append('native rejected')
   actual=b''.join(packet_raw(out.packets[i])for i in range(out.count))
   if actual!=expected['packets']:bad.append('packets')
   if out.count!=expected['count']:bad.append('count')
   if out.queries!=len(expected['queries']):bad.append('querycount')
   state=pos_raw(out.last_position)
   if state[:46]+state[48:]!=expected['last_position'][:46]+expected['last_position'][48:]:bad.append('worldpos')
   if struct.pack('>4f',*out.last_plane)!=expected['last_plane']:bad.append('plane')
   correction=struct.pack('>4f',*out.normal,out.distance)
   if correction!=expected['correction']:bad.append('correction')
   # Original ScaleAdd separately rounds multiplication before addition.
   corrected=[C.c_float(C.c_float(out.normal[k]*out.distance).value+b.position[k]).value for k in range(3)]if out.distance>0 else list(b.position)
   if struct.pack('>3f',*corrected)!=struct.pack('>3f',*expected['position']):bad.append('position')
   counts+=out.count;queries+=out.queries;empty+=out.count==0
   if source_surfaces and spec_files:
    spec=Spec();source=spec_files[case%len(spec_files)].read_bytes();buf=C.create_string_buffer(source);assert lib.mw_vehicle_body_spec_open(C.byref(spec),buf,len(source));mass=C.c_float(1300).value
    moment=bytes.fromhex(core.contact(mass=mass,inertia=list(b.inertia),cg=list(b.local_cg),velocity=list(b.velocity),angular=list(b.angular_velocity),position=list(b.position),orientation=list(b.orientation),point=list(b.position),normal=[0,1,0],friction=[.3,.55])['before'])
    whole=full.complete(b,inp,triangles,mass,spec,surface,moment);native=State.from_buffer_copy(bytes(b));np=Produced();nr=Result();lookup.reads=0;ok=lib.mw_body_ground2d_step(C.byref(native),mass,C.byref(spec),C.byref(inp),lookup,None,0x12345678,C.byref(np),C.byref(nr),);wb=[]
    if not ok:wb.append('native rejected')
    if lookup.reads!=whole['surface_reads']:wb.append('surface lookup count')
    for name,en in [('position','position'),('velocity','velocity'),('angular_velocity','angular')]:
     if struct.pack('>3f',*getattr(native,name))!=struct.pack('>3f',*whole[en]):wb.append(name)
    hit=nr.selected!=C.c_size_t(-1).value
    if hit!=(whole['event']is not None):wb.append('event presence')
    if whole['event']:
     actual_event=struct.pack('>32I',*[C.c_uint32.from_buffer_copy(bytes(nr.event)[k:k+4]).value for k in range(0,128,4)])
     if actual_event!=whole['event']:wb.append('event words')
    complete_cases+=1;complete_events+=hit
    if wb:complete_errors.append(dict(case=case,bad=wb))
   if bad:errors.append(dict(case=case,bad=bad,counts=[out.count,expected['count']],queries=[out.queries,len(expected['queries'])],first_actual=actual[:96].hex(),first_expected=expected['packets'][:96].hex(),correction=[list(out.normal)+[out.distance],list(struct.unpack('>4f',expected['correction']))]))
  report=dict(requested_cases=a.cases,cases=executed,source_bounds=len(bounds_paths),owned_geometry_profiles=geometry_profiles,complete_cases=complete_cases,complete_events=complete_events,complete_mismatches=len(complete_errors),complete_first=complete_errors[:2],source_body_specs=len(spec_files),source_surfaces=len(source_surfaces),contacts=counts,queries=queries,empty_batches=empty,mismatches=len(errors),first=errors[:2],scope='Unchanged original DoInstanceCollision2d including real nested WWorldPos query, source small-list sort and final correction. Packet-only run captures ResolveGroundCollision inputs; complete run also executes unchanged ResolveGroundCollision and React16 through original event creation. Actual source BND shape/mesh vertices and original map triangles supplied; mixed activation stress fixtures include the first source box admitted into its ground path; original owner getter/list activation are explicit boundaries. OBB/dynamic collision not supplied.')
  a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
  if errors or complete_errors:raise SystemExit(1)
if __name__=='__main__':main()
