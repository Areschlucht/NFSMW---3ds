#!/usr/bin/env python3
"""Whole original UpdateCookieTrail, including persistent32-slot ring state."""
import argparse,ctypes as C,json,random,struct,subprocess,tempfile
from pathlib import Path
from road_nav_route_reference import Reference as RouteReference,Nav,State,Route,Vector,ROOT
from vehicle_dolphin_frsqrte import DolphinFrsqrteReference
from vehicle_ppc_reference import DOL_SHA256
class Cookie(C.Structure):_fields_=[('left',C.c_float*2),('right',C.c_float*2),('forward',C.c_float*2)]+[(n,C.c_float) for n in ('length','curvature','left_offset','right_offset')]+[('flags',C.c_uint32),('padding',C.c_uint32),('centre',Vector),('segment_parameter',C.c_uint16),('segment_node',C.c_uint16)]
class Cookies(C.Structure):_fields_=[('count',C.c_uint32),('navigation_index',C.c_uint32),('cursor',C.c_int32),('current',Cookie),('records',Cookie*32),('present',C.c_bool)]
def pack(c):return struct.pack('>10f2I3f2H',*c.left,*c.right,*c.forward,c.length,c.curvature,c.left_offset,c.right_offset,c.flags,0,*c.centre,c.segment_parameter,c.segment_node)
def unpack(raw):
 v=struct.unpack('>10f2I3f2H',raw);c=Cookie();c.left[:]=v[:2];c.right[:]=v[2:4];c.forward[:]=v[4:6]
 for i,n in enumerate(('length','curvature','left_offset','right_offset')):setattr(c,n,v[6+i])
 c.flags=v[10];c.padding=0;c.centre[:]=v[12:15];c.segment_parameter,c.segment_node=v[15:];return c
class Reference(RouteReference):
 def __init__(self,raw,sqrt,roads):
  super().__init__(raw,sqrt,roads,b'',b'');self.extra_allowed+=((0x802fd870,0x802fdc90),(0x802fae5c,0x802fae84),(0x80060a18,0x80060ac0))
 def cookie(self,nav,cookies,spacing):
  self.prepare(nav.geometry,bytes(22));u=self.u;r=self.reg;u.mem_write(self.OWNER,struct.pack('>I',cookies.navigation_index));u.mem_write(self.OWNER+4,struct.pack('>I',0x60005000 if cookies.present else 0));u.mem_write(self.OWNER+8,pack(cookies.current));u.mem_write(self.OWNER+0x4c,struct.pack('>I',int(nav.route.valid)));u.mem_write(self.OWNER+0x98,bytes([nav.route.node_index]));u.mem_write(self.OWNER+0x9a,struct.pack('>H',nav.route.segment));ring=struct.pack('>IiII',cookies.count,cookies.cursor,32,0)+b''.join(pack(c) for c in cookies.records);u.mem_write(0x60005000,ring);u.mem_write(0x7000f000,bytes(4096));self.pair1={};self.instructions=0
  for reg,value in ((r.UC_PPC_REG_1,0x7000ff00),(r.UC_PPC_REG_3,self.OWNER),(r.UC_PPC_REG_LR,0x6000fff0)):u.reg_write(reg,value)
  self.putfloating(1,spacing);u.emu_start(0x802fd870,0x6000fff0,count=100000,timeout=500000)
  if u.reg_read(r.UC_PPC_REG_PC)!=0x6000fff0:raise ValueError('Original cookie budget exceeded')
  out=Cookies.from_buffer_copy(bytes(cookies));out.navigation_index=struct.unpack('>I',u.mem_read(self.OWNER,4))[0];out.current=unpack(bytes(u.mem_read(self.OWNER+8,64)));raw=bytes(u.mem_read(0x60005000,len(ring)));out.count,out.cursor=struct.unpack_from('>Ii',raw)
  for i in range(32):out.records[i]=unpack(raw[16+i*64:80+i*64])
  return out

def verify(dol,dolphin,roads,output,cases):
 rng=random.Random(0x2fd870);trail=Cookies();trail.present=True;trail.cursor=-1;coverage={'insertions':0,'clears':0,'overflow':0,'gated':0}
 with tempfile.TemporaryDirectory(prefix='mw-road-cookie-') as tmp,DolphinFrsqrteReference(dolphin) as sqrt:
  so=Path(tmp)/'nav.so';subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-fno-fast-math','-ffp-contract=off','-shared','-fPIC','-I'+str(ROOT/'include'),*[str(ROOT/'source_bmw'/n) for n in ('mw_original_road_nav.c','mw_original_race_ai.c','mw_ai_adaptive_pid.c','mw_gekko_math.c')],'-lm','-o',str(so)],check=True);fn=C.CDLL(str(so)).mw_original_road_cookie_update;fn.argtypes=[C.POINTER(Nav),C.POINTER(Cookies),C.c_float];fn.restype=C.c_bool;ref=Reference(dol.read_bytes(),sqrt,roads.read_bytes())
  for i in range(cases):
   nav=Nav();nav.route.valid=i%19!=0;nav.route.node_index=i%2;nav.route.segment=i%6538;nav.geometry.cookie_trail=i%17!=0;nav.geometry.parameter=rng.uniform(-.1,1.1);nav.geometry.curvature=rng.uniform(-.5,.5);nav.geometry.position[0][:]=[rng.uniform(-20,20),rng.uniform(-1,1),i*.1];nav.geometry.position[1][:]=[nav.geometry.position[0][0]-4,0,nav.geometry.position[0][2]];nav.geometry.position[2][:]=[nav.geometry.position[0][0]+4,0,nav.geometry.position[0][2]]
   if i%83==0:nav.geometry.position[2][:]=nav.geometry.position[1][:]
   # Long source-forward continuations fill/overflow the actual ring; separate
   # reversed-direction probes exercise ClearCookieTrail and retained current.
   if i%127<100:
    nav.geometry.position[0][:]=[0,0,i*4];nav.geometry.position[1][:]=[-4,0,i*4];nav.geometry.position[2][:]=[4,0,i*4]
   trail.navigation_index=min(trail.count,5);spacing=C.c_float(rng.choice([.1,1,3,100])).value;expected=ref.cookie(nav,trail,spacing);before=Cookies.from_buffer_copy(bytes(trail));assert fn(C.byref(nav),C.byref(trail),spacing)
   if bytes(trail)!=bytes(expected):raise AssertionError((i,'cookie mismatch',bytes(expected).hex(),bytes(trail).hex()))
   coverage['insertions']+=trail.cursor!=before.cursor or trail.count!=before.count;coverage['clears']+=before.count>1 and trail.count==1;coverage['overflow']+=before.count==32 and trail.count==32;coverage['gated']+=not nav.route.valid or not nav.geometry.cookie_trail
 report={'source_dol_sha256':DOL_SHA256,'complete_original_UpdateCookieTrail_calls':cases,'float_bit_or_semantic_state_mismatches':0,'coverage':coverage,'limitations':['Original uninitialized NavCookie.Padding44 is excluded/zeroed; all meaningful fields/ring indices/records compared','Independent full navigation advancement and occlusion ownership remain separate']};output.parent.mkdir(parents=True,exist_ok=True);output.write_text(json.dumps(report,indent=2)+'\n');return report
if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--dol',type=Path,required=True);p.add_argument('--dolphin',type=Path,required=True);p.add_argument('--roads',type=Path,required=True);p.add_argument('--output',type=Path,required=True);p.add_argument('--cases',type=int,default=4096);a=p.parse_args();print(json.dumps(verify(a.dol,a.dolphin,a.roads,a.output,a.cases),indent=2))
