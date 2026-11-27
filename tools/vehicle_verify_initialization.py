#!/usr/bin/env python3
"""Compare source construction/pose/reset numeric paths with bounded original.

Needs private original DOL and exported original profile directories. Exercises
all supplied body profiles, plus deterministic matrix/terrain/missing-ground
and original model-offset/render-pose cases. Does not assert full-game/hardware
or wheel query interface equivalence.
"""
import argparse
import ctypes as C
import json
from pathlib import Path
import random
import struct
import subprocess
import tempfile
from vehicle_initialization_reference import InitializationOriginal
from vehicle_dolphin_frsqrte import DolphinFrsqrteReference
from vehicle_rigid_body_reference import State,Parameters,FIELDS

ROOT=Path(__file__).resolve().parents[1]
F=C.c_float
V3=F*3
M16=F*16
class Construct(C.Structure):
 _fields_=[('physical',Parameters),('local_cg',V3),('drag',V3),('angular_drag',V3),
  ('position',V3),('velocity',V3),('angular_velocity',V3),('matrix',M16),('simable_type',C.c_uint32),('active',C.c_bool)]
class Extra(C.Structure):
 _fields_=[('dimension',V3),('radius',F),('ground_normal',F*4),('status_previous',C.c_uint16),('levers_in_contact',C.c_uint8)]
class PlacementInput(C.Structure):
 _fields_=[('position',V3),('forward',V3),('halfextent_y',F),('gravity',F),('mass',F),
  ('has_suspension',C.c_bool),('wheel_local',V3*4),('spring',F*2),('ride',F*2),('tuning_ride',F),('tunings_present',C.c_bool)]
HEIGHT=C.CFUNCTYPE(C.c_bool,C.c_void_p,C.POINTER(F),C.c_bool,C.c_bool,C.POINTER(C.c_bool),C.POINTER(F))
class Hooks(C.Structure):_fields_=[('height',HEIGHT),('context',C.c_void_p)]
class Placement(C.Structure):
 _fields_=[('position',V3),('matrix',M16),('wheel_query',V3*4),('compression',F*4),
  ('grounded',C.c_bool),('center_hit',C.c_bool),('wheel_hit',C.c_bool*4),('query_count',C.c_uint)]
class Spec(C.Structure):
 _fields_=[('physical_key',C.c_uint32),('spec_key',C.c_uint32),('vectors',F*40),('friction',F*6),
  ('gravity',F),('damping',F),('sleep',F),('base_material',C.c_uint32),('default_box',C.c_uint32),('flags',C.c_bool*5)]
def values(s):
 return [x for name,n in FIELDS for x in getattr(s,name)]+[s.inverse_mass,float(s.status),float(s.flags)]
def compare(a,b,label,tolerance=0):
 if len(a)!=len(b):raise AssertionError(label+' size mismatch')
 errors=[abs(x-y) for x,y in zip(a,b)]
 worst=max(errors,default=0)
 if any(error>tolerance*max(1,abs(x),abs(y)) for x,y,error in zip(a,b,errors)):
  i=max(range(len(errors)),key=errors.__getitem__);raise AssertionError(f'{label}[{i}]: native={a[i]!r}, original={b[i]!r}, error={worst}')
 return worst
def run(a):
 rng=random.Random(0x18483279);counts={'matrix':0,'model_offset':0,'render_matrix':0,'body_construct':0,'body_place':0,'source_placement':0,'terrain_fit':0,'miss_or_no_suspension':0,'source_spec':0,'invalid_atomic':0};worst=0
 with tempfile.TemporaryDirectory(prefix='mw-initialization-') as temp,DolphinFrsqrteReference(a.dolphin_reference) as estimate:
  libpath=Path(temp)/'init.so';subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-Wpedantic','-fno-fast-math','-ffp-contract=off','-shared','-fPIC','-I'+str(ROOT/'include'),
   *[str(ROOT/'source_bmw'/n) for n in ('mw_vehicle_initialization.c','mw_vehicle_body_spec.c','mw_original_rigid_body.c','mw_gekko_math.c')],'-lm','-o',str(libpath)],check=True)
  lib=C.CDLL(str(libpath));ref=InitializationOriginal(a.dol.read_bytes(),estimate)
  lib.mw_vehicle_spawn_matrix.argtypes=[C.POINTER(F),C.POINTER(F),C.POINTER(F)];lib.mw_vehicle_spawn_matrix.restype=C.c_bool
  lib.mw_vehicle_model_offset.argtypes=[C.POINTER(C.c_int16),C.POINTER(F)];lib.mw_vehicle_model_offset.restype=C.c_bool
  lib.mw_vehicle_render_matrix.argtypes=[C.POINTER(F),C.POINTER(F),C.POINTER(F)];lib.mw_vehicle_render_matrix.restype=C.c_bool
  lib.mw_vehicle_body_construct.argtypes=[C.POINTER(Construct),C.POINTER(State),C.POINTER(Extra)];lib.mw_vehicle_body_construct.restype=C.c_bool
  lib.mw_vehicle_body_place.argtypes=[C.POINTER(State),C.POINTER(Extra),C.c_uint32,C.POINTER(F),C.POINTER(F)];lib.mw_vehicle_body_place.restype=C.c_bool
  lib.mw_original_rigid_body_parameters.argtypes=[F,C.POINTER(C.c_int16),C.POINTER(F),C.POINTER(Parameters)];lib.mw_original_rigid_body_parameters.restype=C.c_bool
  lib.mw_vehicle_ground_placement.argtypes=[C.POINTER(PlacementInput),C.POINTER(Hooks),C.POINTER(Placement)];lib.mw_vehicle_ground_placement.restype=C.c_bool
  lib.mw_vehicle_body_spec_open.argtypes=[C.POINTER(Spec),C.c_void_p,C.c_size_t];lib.mw_vehicle_body_spec_open.restype=C.c_bool
  for i in range(a.cases):
   forward=V3(*[rng.uniform(-2,2) for _ in range(3)]);up=V3(*[rng.uniform(-2,2) for _ in range(3)]) if i%3 else None;m=M16()
   assert lib.mw_vehicle_spawn_matrix(forward,up,m)
   worst=max(worst,compare(list(m),ref.matrix(forward,up),'matrix',a.tolerance));counts['matrix']+=1
  for i in range(a.cases):
   extra=(C.c_int16*3)(*(list((4,621,175)) if i==0 else [rng.randrange(-32768,32768) for _ in range(3)]));offset=V3()
   assert lib.mw_vehicle_model_offset(extra,offset)
   worst=max(worst,compare(list(offset),ref.model_offset(extra),'source model offset',a.tolerance));counts['model_offset']+=1
   body=M16(*ref.matrix([rng.uniform(-1,1) for _ in range(3)]));body[12:15]=[rng.uniform(-5000,5000) for _ in range(3)];matrix=M16()
   expected=ref.render_matrix(body,offset)
   assert lib.mw_vehicle_render_matrix(body,offset,matrix)
   worst=max(worst,compare(list(matrix),expected,'source render matrix',a.tolerance));counts['render_matrix']+=1
   # Alias-safe output and rejection retain the destination exactly.
   assert lib.mw_vehicle_render_matrix(body,offset,body);compare(list(body),expected,'inplace render matrix',a.tolerance)
   before=bytes(matrix);bad=V3(float('nan'),0,0);assert not lib.mw_vehicle_render_matrix(body,bad,matrix);assert bytes(matrix)==before;counts['invalid_atomic']+=1
  manifest=json.loads((a.profiles/'manifest.json').read_text())
  for name in manifest['profiles']:
   raw=(a.profiles/(name+'.nvr')).read_bytes();bs=(a.specs/(name+'.nbs')).read_bytes();spec=Spec();assert lib.mw_vehicle_body_spec_open(C.byref(spec),bs,len(bs));counts['source_spec']+=1
   assert spec.physical_key==struct.unpack_from('<I',raw,16)[0]
   compare(list(spec.vectors)+list(spec.friction)+[spec.gravity,spec.damping,spec.sleep],struct.unpack_from('<49f',bs,128),'spec bytes')
   corrupt=bytearray(bs);corrupt[-1]^=1;before=bytes(spec);assert not lib.mw_vehicle_body_spec_open(C.byref(spec),bytes(corrupt),len(corrupt));assert bytes(spec)==before;counts['invalid_atomic']+=1
   physical=Parameters();extent=(C.c_int16*3)(*struct.unpack_from('<3h',raw,620));mass=struct.unpack_from('<f',raw,628)[0];tensor=V3(*struct.unpack_from('<3f',raw,632))
   assert lib.mw_original_rigid_body_parameters(mass,extent,tensor,C.byref(physical))
   for active in (False,True):
    p=Construct();p.physical=physical;p.local_cg[:]=spec.vectors[36:39];p.drag[:]=spec.vectors[4:7];p.angular_drag[:]=spec.vectors[24:27]
    p.position[:]=[rng.uniform(-5000,5000) for _ in range(3)];p.velocity[:]=[rng.uniform(-40,40) for _ in range(3)];p.angular_velocity[:]=[rng.uniform(-3,3) for _ in range(3)]
    p.matrix[:]=ref.matrix((rng.uniform(-1,1),0,rng.uniform(-1,1)));p.simable_type=1;p.active=active
    native=State();extra=Extra();assert lib.mw_vehicle_body_construct(C.byref(p),C.byref(native),C.byref(extra))
    original,expected=ref.construct(p);worst=max(worst,compare(values(native),values(original),name+' construct',a.tolerance))
    compare(list(extra.dimension),expected['dimension'],name+' dimension');compare([extra.radius],[expected['radius']],name+' radius',a.tolerance)
    assert extra.status_previous==expected['status_previous']==0 and extra.levers_in_contact==expected['levers']==0;counts['body_construct']+=1
    native.force[:]=(1,2,3);native.torque[:]=(4,5,6);native.flags|=2;native.status=1
    matrix=ref.matrix((1,.05,.5));pos=V3(*[rng.uniform(-100,100) for _ in range(3)])
    for typ in (0,1):
     before=State.from_buffer_copy(bytes(native));original,expected=ref.place(before,typ,matrix,pos)
     assert lib.mw_vehicle_body_place(C.byref(native),C.byref(extra),typ,M16(*matrix),pos)
     worst=max(worst,compare(values(native),values(original),name+' place',a.tolerance));assert extra.status_previous==expected['status_previous']==native.flags;counts['body_place']+=1
  for i in range(a.cases):
   p=PlacementInput();p.position[:]=(rng.uniform(-3000,3000),rng.uniform(-20,20),rng.uniform(-3000,3000));p.forward[:]=(rng.uniform(-1,1),0,rng.uniform(-1,1))
   p.halfextent_y=.621;p.gravity=-9.812800407409668;p.mass=1300;p.has_suspension=i%11!=0;p.spring[:]=(160,180);p.ride[:]=(5.3,5.8)
   p.tunings_present=i%2!=0;p.tuning_ride=rng.uniform(-3,3)
   for w,(x,z) in enumerate([(-.8,1.5),(.8,1.5),(-.8,-1.3),(.8,-1.3)]):p.wheel_local[w][:]=(x,.4,z)
   slope=(rng.uniform(-.2,.2),rng.uniform(-.2,.2));calls=[];missing=i%7
   def provider(call,point,rigorous,road):
    return not (missing==0 and call==0 or missing in (1,2) and call==missing),F(point[0]*slope[0]+point[2]*slope[1]+3).value
   def height(context,point,rigorous,road,hit,out):
    call=len(calls);calls.append((list(point[:3]),rigorous,road));hit[0],out[0]=provider(call,point,rigorous,road);return True
   callback=HEIGHT(height);hooks=Hooks(callback,None);result=Placement();assert lib.mw_vehicle_ground_placement(C.byref(p),C.byref(hooks),C.byref(result))
   assert result.query_count==len(calls) and calls[0][1:]==(True,False)
   assert all(c[1:]==(False,True) for c in calls[1:])
   original=ref.placement(p,provider)
   worst=max(worst,compare(list(result.position),original['position'],'full source placement position',a.tolerance),compare(list(result.matrix),original['matrix'],'full source placement matrix',a.tolerance))
   assert result.grounded==original['grounded'] and len(calls)==len(original['queries'])
   for native_query,source_query in zip(calls,original['queries']):
    compare(native_query[0],source_query[0],'source placement query');assert native_query[1:]==source_query[1:]
   counts['source_placement']+=1
   if not p.has_suspension:counts['miss_or_no_suspension']+=1;continue
   if missing in (0,1,2):
    assert not result.grounded;compare(list(result.position),list(p.position),'miss original position');counts['miss_or_no_suspension']+=1;continue
   if p.tunings_present:counts['terrain_fit']+=1;continue
   points=[]
   for w in range(4):
    point=list(result.wheel_query[w]);height_value=F(point[0]*slope[0]+point[2]*slope[1]+3).value
    ride=F(p.ride[w>>1]*F(.02539999969303608).value).value
    point[1]=F(F(p.halfextent_y+height_value).value+F(ride-result.compression[w]).value).value;points.append(point)
   average=[0,0,0]
   for local in p.wheel_local:
    for k in (0,2):average[k]=F(F(local[k]*.25).value+average[k]).value
   expected_pos,expected_matrix=ref.terrain_fit(points,average)
   worst=max(worst,compare(list(result.position),expected_pos,'terrain position',a.tolerance),compare(list(result.matrix),expected_matrix,'terrain matrix',a.tolerance));counts['terrain_fit']+=1
  report={'schema':1,'counts':counts,'max_absolute_error':worst,'relative_tolerance':a.tolerance,'render_pose':{'offset_window':'802D21DC..802D2274','basis_function':'8005D548','pose_window':'802D645C..802D64A8','original_root_extra_mm':[4,621,175],'output_axes':'original renderer (native z,-x,y), not viewer coordinates'},'limitations':['Bounded unmodified PPC numeric windows; allocator/grid/world interfaces supplied separately','PS functional emulator model is not a hardware trace','Render velocity-history updates before pose window are outside numeric pose helper','Actual live terrain face lookup and Wheel::InitPosition contacts are separate integration requirements']}
  if a.output:a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_text(json.dumps(report,indent=2)+'\n')
  print(json.dumps(report,indent=2))
if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__)
 for n in ('dol','dolphin-reference','profiles','specs'):p.add_argument('--'+n,type=Path,required=True)
 p.add_argument('--cases',type=int,default=256);p.add_argument('--tolerance',type=float,default=0);p.add_argument('--output',type=Path);run(p.parse_args())
