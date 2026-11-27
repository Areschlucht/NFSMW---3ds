#!/usr/bin/env python3
"""Compare bounded portable wheel-world producers with unchanged original PPC.
Private inputs required; no original assets are written into the repository.
"""
import argparse,ctypes as C,hashlib,json,math,random,struct,subprocess,tempfile
from pathlib import Path
from source_wheel_world_reference import OriginalWheelWorldReference
from vehicle_dolphin_frsqrte import DolphinFrsqrteReference
from build_wheel_surfaces import build as build_surfaces
ROOT=Path(__file__).resolve().parents[1]
class Face(C.Structure):
 _fields_=[('a',C.c_float*3),('key',C.c_uint32),('b',C.c_float*3),('flags',C.c_uint32),('c',C.c_float*3),('mat',C.c_uint8),('attr',C.c_uint8),('pad',C.c_uint16)]
class Position(C.Structure):
 _fields_=[('face',Face),('flags',C.c_uint32),('offset',C.c_float),('key',C.c_uint32)]
class Entry(C.Structure):
 _fields_=[('ci',C.c_void_p),('asset',C.c_void_p),('bytes',C.c_size_t),('cioff',C.c_uint32),('aoff',C.c_uint32),('order',C.c_uint32),*[(k,C.c_uint16) for k in ('section','collision','index','runtimeflags','group','instanceindex')]]
class List(C.Structure):_fields_=[('entries',C.POINTER(Entry)),('count',C.c_size_t),('original',C.c_bool)]
class Vec(C.Structure):_fields_=[('x',C.c_float),('y',C.c_float),('z',C.c_float)]
class Surface(C.Structure):_fields_=[('key',C.c_uint32),('lat',C.c_float),('drive',C.c_float),('rolling',C.c_float),('stick',C.c_float)]
class Wheel(C.Structure):_fields_=[('position',Position),('plane',C.c_float*4),('sticky_key',C.c_uint32),('stick',C.c_float)]
class World(C.Structure):
 _fields_=[('wheels',Wheel*4),('tri',C.POINTER(Face)),('tri_count',C.c_size_t),('surfaces',C.POINTER(Surface)),('surface_count',C.c_size_t),('radii',C.c_float*4),('compression',C.c_float*4),('dt',C.c_float),('height',C.c_float),('unknown',C.c_uint32),('cache',C.c_bool),('order',C.c_bool)]
class Query(C.Structure):_fields_=[('present',C.c_bool),('normal',Vec),('w',C.c_float),('lat',C.c_float),('drive',C.c_float),('rolling',C.c_float)]
def face_raw(f):return struct.pack('>3fI3fI3fBBH',*f.a,f.key,*f.b,f.flags,*f.c,f.mat,f.attr,f.pad)
def pos_raw(p):return face_raw(p.face)+struct.pack('>IfI',p.flags,p.offset,p.key)
def face_open(raw):
 a=struct.unpack('>3fI3fI3fBBH',raw);return Face((C.c_float*3)(*a[:3]),a[3],(C.c_float*3)(*a[4:7]),a[7],(C.c_float*3)(*a[8:11]),*a[11:])
def instances(nwc):
 for k in range(struct.unpack_from('<I',nwc,8)[0]):
  _,off,size,n,*_=struct.unpack_from('<8I',nwc,64+k*32)
  for j in range(n):
   at=off+16+j*96;ao,ab=struct.unpack_from('<2I',nwc,at)
   ci=nwc[at+32:at+96];article=nwc[off+ao:off+ao+ab]
   if struct.unpack_from('>H',article)[0]:yield ci,article

def verify(args):
 with tempfile.TemporaryDirectory() as td,DolphinFrsqrteReference(args.dolphin_reference) as estimate:
  so=Path(td)/'wheel.so'
  subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-ffp-contract=off','-fPIC','-shared','-I'+str(ROOT/'include'),*[str(ROOT/'source_bmw'/x) for x in ('mw_wheel_world.c','world_collision_query.c','mw_gekko_math.c','mw_physics_contact_frame.c')],'-lm','-o',str(so)],check=True)
  lib=C.CDLL(str(so));lib.mw_wheel_world_build_triangles.argtypes=[C.POINTER(List),C.POINTER(C.c_float),C.c_float,C.POINTER(Face),C.c_size_t,C.POINTER(C.c_size_t)]
  lib.mw_wheel_world_position_update.argtypes=[C.POINTER(Position),C.POINTER(C.c_float),C.POINTER(Face),C.c_size_t,C.POINTER(C.c_float),C.c_bool,C.c_bool,C.c_uint32]
  lib.mw_wheel_world_query.argtypes=[C.c_void_p,C.c_uint,C.POINTER(Vec),C.POINTER(Vec),C.POINTER(Query)];lib.mw_wheel_world_query.restype=C.c_bool
  _,catalogue=build_surfaces(args.attributes);surfaces=(Surface*len(catalogue['surfaces']))(*[Surface(r['key'],*r['values']) for r in catalogue['surfaces']])
  lib.mw_wheel_world_init_positions.argtypes=[C.POINTER(World),C.POINTER(C.c_float),C.POINTER(Vec),C.POINTER(Vec),C.POINTER(Vec),C.POINTER(Query),C.POINTER(Vec),C.POINTER(Vec)]
  lib.mw_wheel_world_init_positions.restype=C.c_bool
  wheel_cases=0;init_cases=0
  ref=OriginalWheelWorldReference(args.dol.read_bytes(),estimate);rng=random.Random(0x308b8c);mesh_cases=0;query_cases=0;instructions=0
  all_instances=list(instances(args.nwc.read_bytes()))
  for ci,article in all_instances[::max(1,len(all_instances)//args.cases)][:args.cases]:
   point=[-x for x in struct.unpack_from('>3f',ci,48)];point[0]+=rng.uniform(-3,3);point[2]+=rng.uniform(-3,3)
   radius=rng.uniform(.5,12);cib=C.create_string_buffer(ci);ab=C.create_string_buffer(article)
   e=Entry(C.addressof(cib),C.addressof(ab),len(article));lst=List(C.pointer(e),1,True);out=(Face*10000)();n=C.c_size_t()
   code=lib.mw_wheel_world_build_triangles(C.byref(lst),(C.c_float*3)(*point),radius,out,10000,C.byref(n))
   if code:raise ValueError(('portable mesh rejected',code))
   ppc=ref.build_triangles([(ci,article)],point,radius);instructions+=ref.instructions
   native=b''.join(face_raw(out[i]) for i in range(n.value))
   if b''.join(native[i:i+46] for i in range(0,len(native),48))!=b''.join(ppc[i:i+46] for i in range(0,len(ppc),48)):
    first=next((i for i,(a,b) in enumerate(zip(native,ppc)) if a!=b),min(len(native),len(ppc)))
    raise ValueError(('mesh differs',mesh_cases,len(native)//48,len(ppc)//48,first,native[first//48*48:first//48*48+48].hex(),ppc[first//48*48:first//48*48+48].hex()))
   mesh_cases+=1
   if not n.value:continue
   state=Position();plane=(C.c_float*4)();rawstate=bytes(60);rawplane=bytes(16)
   # Follow genuine original selected terrain faces, including cache hits,
   # raised-face acceptance, miss/keepvalid and original attribute4 behavior.
   for j in range(12):
    f=out[j%n.value]
    pt=[sum(v[k] for v in (f.a,f.b,f.c))/3 for k in range(3)]
    pt[1]+=rng.uniform(-1.5,1.5)
    if j%5==4:pt[0]+=500
    offset=rng.uniform(0,1);state.offset=offset;rawstate=rawstate[:52]+struct.pack('>f',offset)+rawstate[56:]
    cache=j%3==0;keep=j%7!=0
    expected=ref.worldpos_update(rawstate,rawplane,ppc,pt,cache,keep);instructions+=ref.instructions
    valid=lib.mw_wheel_world_position_update(C.byref(state),plane,out,n.value,(C.c_float*3)(*pt),cache,keep,0x5a0a54bd)
    actualplane=struct.pack('>4f',*plane)
    if pos_raw(state)[:46]+pos_raw(state)[48:]!=expected['state'][:46]+expected['state'][48:] or actualplane!=expected['plane'] or valid!=int(expected['valid']):
     raise ValueError(('query differs',mesh_cases,j,pos_raw(state).hex(),expected['state'].hex(),actualplane.hex(),expected['plane'].hex()))
    rawstate,rawplane=expected['state'],expected['plane'];query_cases+=1
   world=World();world.tri=out;world.tri_count=n.value;world.surfaces=surfaces;world.surface_count=len(surfaces);world.order=True;world.unknown=0x5a0a54bd;world.cache=True;world.height=1.5
   rawstate=bytes(60);rawplane=bytes(16)
   for j in range(8):
    f=out[j%n.value];pt=[sum(v[k] for v in (f.a,f.b,f.c))/3 for k in range(3)];pt[1]+=.35
    matrix=[1,0,0,0,0,1,0,0,0,0,1,0,*pt,1]
    linear=[rng.uniform(-20,20),rng.uniform(-2,2),rng.uniform(-20,20)];angular=[rng.uniform(-1,1) for _ in range(3)];mount=[.7,-.1,1.2];cg=[.05,.12,0]
    dt=0 if j==0 else 1/60;radius=.35;compression=.1 if j%2 else 0
    expected=ref.wheel_query(rawstate,rawplane,ppc,mount,matrix,cg,linear,angular,dt,radius,1.5,compression,True);instructions+=ref.instructions
    world.radii[0]=radius;world.compression[0]=compression;world.dt=dt
    q=Query();ok=lib.mw_wheel_world_query(C.byref(world),0,C.byref(Vec(*expected['point'])),C.byref(Vec(*expected['velocity'])),C.byref(q))
    actual=world.wheels[0]
    if not ok:raise ValueError(('Wheel query rejected source material',mesh_cases,j,hex(struct.unpack_from('>I',expected['state'],56)[0])))
    actualplane=struct.pack('>4f',*actual.plane)
    if pos_raw(actual.position)[:46]+pos_raw(actual.position)[48:]!=expected['state'][:46]+expected['state'][48:] or actualplane!=expected['plane']:
     raise ValueError(('whole Wheel query differs',mesh_cases,j,pos_raw(actual.position).hex(),expected['state'].hex(),actualplane.hex(),expected['plane'].hex()))
    rawstate,rawplane=expected['state'],expected['plane'];wheel_cases+=1
   # Execute real InitPosition through UpdatePosition up to Attrib lookup.
   # The six IRigidBody numeric getters are explicit captured interfaces; the
   # original matrix-position assembly and zero-CG/dt/cache arguments execute.
   initialized=World();initialized.tri=out;initialized.tri_count=n.value;initialized.surfaces=surfaces;initialized.surface_count=len(surfaces);initialized.order=True;initialized.unknown=0x5a0a54bd;initialized.height=1.5
   angle=rng.uniform(-math.pi,math.pi);co=math.cos(angle);si=math.sin(angle)
   f=out[0];pt=[sum(v[k] for v in (f.a,f.b,f.c))/3 for k in range(3)];pt[1]+=.35
   matrix=[co,0,-si,0,0,1,0,0,si,0,co,0,*pt,1]
   # Round all captured interface scalars before the original and portable paths.
   matrix=list(struct.unpack('>16f',struct.pack('>16f',*matrix)))
   linear=Vec(rng.uniform(-20,20),rng.uniform(-2,2),rng.uniform(-20,20));angular=Vec(*[rng.uniform(-1,1) for _ in range(3)])
   mounts=(Vec*4)(Vec(-.7,-.1,1.2),Vec(.7,-.1,1.2),Vec(-.7,-.1,-1.2),Vec(.7,-.1,-1.2))
   for i in range(4):initialized.radii[i]=.35
   qs=(Query*4)();points=(Vec*4)();velocities=(Vec*4)()
   if not lib.mw_wheel_world_init_positions(C.byref(initialized),(C.c_float*16)(*matrix),mounts,C.byref(linear),C.byref(angular),qs,points,velocities):raise ValueError('Source wheel initialization rejected')
   for i in range(4):
    expected=ref.init_position(bytes(60),bytes(16),ppc,[mounts[i].x,mounts[i].y,mounts[i].z],matrix,[linear.x,linear.y,linear.z],[angular.x,angular.y,angular.z],initialized.radii[i],initialized.height);instructions+=ref.instructions
    actual=initialized.wheels[i]
    if pos_raw(actual.position)[:46]+pos_raw(actual.position)[48:]!=expected['state'][:46]+expected['state'][48:] or struct.pack('>4f',*actual.plane)!=expected['plane']:
     raise ValueError(('Original InitPosition state differs',mesh_cases,i,pos_raw(actual.position).hex(),expected['state'].hex()))
    for name,v in [('point',points[i]),('velocity',velocities[i])]:
     if struct.pack('>3f',v.x,v.y,v.z)!=struct.pack('>3f',*expected[name]):raise ValueError(('Original InitPosition '+name+' differs',mesh_cases,i,[v.x,v.y,v.z],expected[name]))
    init_cases+=1
  lib.mw_wheel_world_end_frame.argtypes=[C.POINTER(World),C.c_float];lib.mw_wheel_world_end_frame.restype=C.c_bool
  sticky_cases=0
  for row in catalogue['surfaces']:
   fresh=row['key'];stick=row['values'][3]
   for old,lock in [(fresh,1.0),(0x18605f47,10.0),(0x19db2f1e,0.0)]:
    world=World();world.surfaces=surfaces;world.surface_count=len(surfaces);world.order=True;world.unknown=0x5a0a54bd;world.height=1.5;world.radii[0]=.35
    world.wheels[0].sticky_key=old;world.wheels[0].stick=lock
    face=Face((C.c_float*3)(-10,0,-10),fresh,(C.c_float*3)(10,0,-10),0,(C.c_float*3)(0,0,10),0,0,0)
    world.tri=C.pointer(face);world.tri_count=1
    expected=ref.surface_update(old,lock,fresh,stick);instructions+=ref.instructions
    q=Query()
    if not lib.mw_wheel_world_query(C.byref(world),0,C.byref(Vec(0,.3,0)),C.byref(Vec(0,0,0)),C.byref(q)):raise ValueError('Surface query rejected')
    actual=(world.wheels[0].sticky_key,world.wheels[0].stick)
    if actual!=expected:raise ValueError(('Source sticky surface differs',actual,expected))
    for dt in (1/60,.01,10):
     before=world.wheels[0].stick;expected_time=ref.surface_time(before,dt);instructions+=ref.instructions
     if not lib.mw_wheel_world_end_frame(C.byref(world),dt) or world.wheels[0].stick!=expected_time:raise ValueError('Source sticky timer differs')
    sticky_cases+=1
  return dict(original_dol_sha256=hashlib.sha256(args.dol.read_bytes()).hexdigest(),nwc_sha256=hashlib.sha256(args.nwc.read_bytes()).hexdigest(),mesh_cases=mesh_cases,query_cases=query_cases,wheel_cases=wheel_cases,init_cases=init_cases,sticky_cases=sticky_cases,original_instructions=instructions,result='PASS',limits='Bounded source numeric queries and provided ordered cache. InitPosition uses captured actual IRigidBody numeric getter interfaces. Cache producer, Attrib registry, full body frame and hardware are separate evidence.')
if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--dol',type=Path,required=True);p.add_argument('--nwc',type=Path,required=True);p.add_argument('--dolphin-reference',type=Path,required=True);p.add_argument('--attributes',type=Path,required=True);p.add_argument('--cases',type=int,default=100);p.add_argument('--output',type=Path)
 args=p.parse_args();result=verify(args);print(json.dumps(result,indent=2))
 if args.output:args.output.write_text(json.dumps(result,indent=2)+'\n')
