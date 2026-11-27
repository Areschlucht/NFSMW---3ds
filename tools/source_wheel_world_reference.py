"""Unmodified USA Wheel.UpdatePosition/WWorldPos tri-list PPC oracle.

Caller supplies the pinned original executable and pinned external Dolphin
frsqrte model. Actual original instructions execute; no game bytes bundled.
Attrib construction after8021C878 and source cache producer are separate.
"""
import struct
from map_recovery_contact_reference import OriginalContactReference
from unicorn.ppc_const import *

class OriginalWheelWorldReference(OriginalContactReference):
 def __init__(self,raw,estimate):
  super().__init__(raw,estimate)
  self.extra_allowed=((0x80308044,0x80308080),(0x80308560,0x80308a2c),
   (0x80308b8c,0x80308da0),(0x8021c700,0x8021c878),
   (0x801935a4,0x801935e8),(0x80193420,0x80193458),
   (0x801930e8,0x80193110),(0x801918a0,0x801918ec),
   (0x802f4cd0,0x802f5864),(0x80307c2c,0x80307cc8))
  self.u.mem_map(0x61000000,0x1000000)
 def _hook(self,u,address,size,data):
  # Captured IRigidBody interface boundary only. All InitPosition and nested
  # Wheel.UpdatePosition instructions remain unchanged until material lookup.
  if 0x60006000<=address<0x60006018 and getattr(self,'init_getters',False):
   index=(address-0x60006000)//4
   if index==0:
    u.mem_write(u.reg_read(UC_PPC_REG_4),struct.pack('>16f',*self.init_matrix))
   else:
    pointer={1:0x60006100,2:0x60003100,3:0x60003200,4:0x60002000,5:0x60006200}[index]
    if index==5:u.mem_write(u.reg_read(UC_PPC_REG_3),bytes(u.mem_read(pointer,16)))
    else:u.reg_write(UC_PPC_REG_3,pointer)
   u.reg_write(UC_PPC_REG_PC,u.reg_read(UC_PPC_REG_LR));return
  if address==getattr(self,'slice_end',None):u.emu_stop();return
  return super()._hook(u,address,size,data)
 def _run(self,start,end,registers):
  self.instructions=0;self.pair1={};self.slice_end=end
  for r,v in [(UC_PPC_REG_1,0x7000f000),(UC_PPC_REG_LR,0x6000fff0),*registers]:self.u.reg_write(r,v)
  self.u.emu_start(start,end,timeout=2000000,count=1000000)
  if self.u.reg_read(UC_PPC_REG_PC)!=end:raise ValueError('Original wheel-world budget exceeded')
 def _triangles(self,raw):
  if len(raw)%48 or len(raw)>0x300000:raise ValueError('Invalid source face buffer')
  u=self.u;u.mem_write(0x61100000,raw or bytes(48))
  # WCollider+60 contains the original vector of face-block pointers.
  u.mem_write(0x60002000,bytes(0x80));u.mem_write(0x60002060,struct.pack('>4I',0x60002100,0x60002104,0,0x60002104))
  u.mem_write(0x60002100,struct.pack('>I',0x60002200))
  u.mem_write(0x60002200,struct.pack('>4I',0x61100000,0x61100000+len(raw),0,0x61400000))
 def worldpos_update(self,state,plane,triangles,point,usecache,keepvalid=True,unknown_surface=0x5a0a54bd):
  if len(state)!=60 or len(plane)!=16:raise ValueError('Invalid source state')
  self._triangles(triangles);u=self.u
  u.mem_write(0x60001000,state);u.mem_write(0x60001100,plane);u.mem_write(0x60001200,struct.pack('>3f',*point))
  # The original global holds the runtime Attrib identity. Replace relocation
  # with the caller's original collection-key token, preserving identity tests.
  u.mem_write(0x80496a68,struct.pack('>I',unknown_surface))
  self._run(0x80308b8c,0x6000fff0,[(UC_PPC_REG_3,0x60001000),(UC_PPC_REG_4,0x60001200),(UC_PPC_REG_5,0x60001100),(UC_PPC_REG_6,int(usecache)),(UC_PPC_REG_7,0x60002000),(UC_PPC_REG_8,int(keepvalid))])
  return dict(state=bytes(u.mem_read(0x60001000,60)),plane=bytes(u.mem_read(0x60001100,16)),valid=bool(u.reg_read(UC_PPC_REG_3)),instructions=self.instructions)
 def wheel_query(self,state,plane,triangles,mount,matrix,cg_offset,linear,angular,dt,radius,body_height,compression=0,usecache=True,unknown_surface=0x5a0a54bd):
  self._triangles(triangles);u=self.u;wheel=0x60001000
  u.mem_write(wheel,bytes(0x140));u.mem_write(wheel,state);u.mem_write(wheel+0x3c,plane)
  u.mem_write(wheel+0x6c,struct.pack('>3f',*mount));u.mem_write(wheel+0x78,struct.pack('>f',compression))
  u.mem_write(0x60003000,struct.pack('>16f',*matrix))
  for p,v in [(0x60003100,angular),(0x60003200,linear),(0x60003300,cg_offset)]:u.mem_write(p,struct.pack('>3f',*v))
  u.mem_write(0x80496a68,struct.pack('>I',unknown_surface))
  for r,v in [(1,dt),(2,radius),(3,body_height)]:self.putfloating(r,struct.unpack('>f',struct.pack('>f',v))[0])
  self._run(0x8021c700,0x8021c878,[(UC_PPC_REG_3,wheel),(UC_PPC_REG_4,0x60003100),(UC_PPC_REG_5,0x60003200),(UC_PPC_REG_6,0x60003000),(UC_PPC_REG_7,0x60003300),(UC_PPC_REG_8,int(usecache)),(UC_PPC_REG_9,0x60002000)])
  return dict(state=bytes(u.mem_read(wheel,60)),plane=bytes(u.mem_read(wheel+0x3c,16)),point=struct.unpack('>3f',bytes(u.mem_read(wheel+0x4c,12))),velocity=struct.unpack('>3f',bytes(u.mem_read(wheel+0x8c,12))),instructions=self.instructions)
 def build_triangles(self,instances,center,radius):
  if len(instances)>2048:raise ValueError('Instance capacity')
  u=self.u;asset_at=0x61400000;ci_at=0x61000000;list_at=0x61030000
  pointers=[]
  for raw,article in instances:
   if len(raw)!=64 or len(article)>0x20000 or asset_at+len(article)>0x62000000:raise ValueError('Article capacity')
   ci=bytearray(raw);struct.pack_into('>I',ci,28,asset_at)
   u.mem_write(ci_at,bytes(ci));u.mem_write(asset_at,article);pointers.append(ci_at)
   ci_at+=64;asset_at=(asset_at+len(article)+15)&~15
  if pointers:u.mem_write(list_at,struct.pack('>'+str(len(pointers))+'I',*pointers))
  u.mem_write(0x60004000,struct.pack('>4I',list_at,list_at+len(pointers)*4,0,list_at+len(pointers)*4))
  u.mem_write(0x60004100,struct.pack('>3f',*center))
  self._triangles(b'')
  u.mem_write(0x60002070,struct.pack('>I',0x60002200))
  self.putfloating(1,struct.unpack('>f',struct.pack('>f',radius))[0])
  self._run(0x802f4cd0,0x6000fff0,[(UC_PPC_REG_3,0x60000000),(UC_PPC_REG_4,0x60004000),(UC_PPC_REG_5,0x60004100),(UC_PPC_REG_6,0x60002060)])
  end=struct.unpack('>I',bytes(u.mem_read(0x60002204,4)))[0]
  if not 0x61100000<=end<=0x61400000:raise ValueError('Original triangle capacity exceeded')
  return bytes(u.mem_read(0x61100000,end-0x61100000))
 def surface_update(self,old_key,lock,new_key,new_stick):
  # Actual static collection instances: layout already present, reference
  # count>1, no per-instance override. Thus original Assign/Unlayout execute
  # without allocation/deallocation; registry loading is an external boundary.
  self.extra_allowed+=((0x8021c4b0,0x8021c55c),(0x8005710c,0x800571d8),(0x80056f6c,0x8005700c))
  u=self.u;wheel=0x60001000;old=0x60005000;new=old if old_key==new_key else 0x60005100
  u.mem_write(wheel,bytes(0x140));u.mem_write(old,bytes(0x40));u.mem_write(new,bytes(0x40))
  for collection in set((old,new)):
   u.mem_write(collection+0x18,struct.pack('>2I',0x60005200,2));u.mem_write(collection+0x24,struct.pack('>I',1))
  u.mem_write(0x60005200,bytes(0x100));u.mem_write(0x600052f4,struct.pack('>f',new_stick))
  u.mem_write(wheel+0x9c,struct.pack('>5I',0,old,0x60005200,0,0));u.mem_write(wheel+0xb0,struct.pack('>f',lock))
  u.mem_write(0x60005300,struct.pack('>5I',0,new,0x60005200,0,0))
  self._run(0x8021c4f0,0x6000fff0,[(UC_PPC_REG_3,wheel),(UC_PPC_REG_4,0x60005300)])
  held=struct.unpack('>I',bytes(u.mem_read(wheel+0xa0,4)))[0]
  return (new_key if held==new else old_key,struct.unpack('>f',bytes(u.mem_read(wheel+0xb0,4)))[0])
 def surface_time(self,lock,dt):
  self.extra_allowed+=((0x8021c4b0,0x8021c4f0),)
  self.u.mem_write(0x60001000,bytes(0x140));self.u.mem_write(0x600010b0,struct.pack('>f',lock));self.putfloating(1,struct.unpack('>f',struct.pack('>f',dt))[0])
  self._run(0x8021c4b0,0x6000fff0,[(UC_PPC_REG_3,0x60001000)])
  return struct.unpack('>f',bytes(self.u.mem_read(0x600010b0,4)))[0]

 def init_position(self,state,plane,triangles,mount,matrix,linear,angular,radius,body_height,compression=0,unknown_surface=0x5a0a54bd):
  self._triangles(triangles);u=self.u;wheel=0x60001000
  self.extra_allowed+=((0x8021c8d0,0x8021ca50),)
  u.mem_write(wheel,bytes(0x140));u.mem_write(wheel,state);u.mem_write(wheel+0x3c,plane)
  u.mem_write(wheel+0x6c,struct.pack('>3f',*mount));u.mem_write(wheel+0x78,struct.pack('>f',compression))
  body=0x60006300;vtable=0x60006400
  u.mem_write(body,struct.pack('>2I',0,vtable));u.mem_write(vtable,bytes(0xc0))
  for index,slot in enumerate((0x8c,0x4c,0x5c,0x54,0xb4,0xa4)):
   u.mem_write(vtable+slot,struct.pack('>I',0x60006000+index*4))
  u.mem_write(0x60006100,struct.pack('>3f',*matrix[12:15]))
  u.mem_write(0x60006200,struct.pack('>4f',1,body_height*.5,1,1))
  for address,vector in ((0x60003100,angular),(0x60003200,linear)):
   u.mem_write(address,struct.pack('>3f',*vector))
  u.mem_write(0x80496a68,struct.pack('>I',unknown_surface))
  self.init_matrix=matrix;self.init_getters=True
  self.putfloating(1,struct.unpack('>f',struct.pack('>f',radius))[0])
  try:self._run(0x8021c8d0,0x8021c878,[(UC_PPC_REG_3,wheel),(UC_PPC_REG_4,body)])
  finally:self.init_getters=False
  return dict(state=bytes(u.mem_read(wheel,60)),plane=bytes(u.mem_read(wheel+0x3c,16)),point=struct.unpack('>3f',bytes(u.mem_read(wheel+0x4c,12))),velocity=struct.unpack('>3f',bytes(u.mem_read(wheel+0x8c,12))),instructions=self.instructions)
