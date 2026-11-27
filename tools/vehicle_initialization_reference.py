"""Bounded original numeric spawn reference; no executable bytes are embedded.

Executes the unmodified source matrix helper and terrain-fit arithmetic. Calls
to allocation/events/world interfaces are outside these windows. Paired-single
and reciprocal estimate use the existing bounded Gekko model, not console traces.
"""
import hashlib
import struct
from map_recovery_contact_reference import OriginalContactReference
from vehicle_ppc_reference import DOL_SHA256

class InitializationOriginal(OriginalContactReference):
 def __init__(self,raw,estimate):
  if hashlib.sha256(raw).hexdigest()!=DOL_SHA256:raise ValueError('Unexpected original revision')
  super().__init__(raw,estimate)
  self.extra_allowed=((0x80278a30,0x80278bc0),(0x80193010,0x80193498),(0x801935e8,0x80193650),
   (0x80041a80,0x80041ac0),(0x80213db8,0x80213f10),(0x80314950,0x80314a3c),
   (0x80232e74,0x8023323c),(0x802337f0,0x80233c2c),(0x80193814,0x80193a60),
   (0x80193498,0x801935e8),(0x802346c8,0x802347a0),(0x802139e4,0x80213f10),
   (0x802440a4,0x8024411c),(0x80247930,0x802479a0),(0x80268e28,0x80268e3c),
   (0x802d21dc,0x802d2274),(0x8005d548,0x8005d5e0),
   (0x802d645c,0x802d64a8),(0x80329e5c,0x80329ea0),(0x8010ab58,0x8010abcc))
 def _hook(self,u,pc,size,data):
  if hasattr(self,'placement_input') and pc in (0x60018000,0x60018004,0x60018008,0x6001800c,0x60018010,0x60018014,0x802f0fdc,0x80308080,0x80308da0):
   p=self.placement_input;r=self.reg;a3=u.reg_read(r.UC_PPC_REG_3);a4=u.reg_read(r.UC_PPC_REG_4)
   if pc==0x60018000:u.mem_write(a3,struct.pack('>3f',1,p.halfextent_y,2))
   elif pc==0x60018004:
    if bytes(u.mem_read(a4,12))!=bytes(12):raise ValueError('Original did not zero initial velocities')
   elif pc==0x60018008:self.putfloating(1,p.gravity)
   elif pc==0x6001800c:self.putfloating(1,p.mass)
   elif pc==0x60018010:u.reg_write(r.UC_PPC_REG_3,0x60016000 if p.tunings_present else 0)
   elif pc in (0x802f0fdc,0x80308080):
    point=struct.unpack('>3f',u.mem_read(a4,12));center=pc==0x802f0fdc
    hit,height=self.height_provider(len(self.placement_queries),point,center,not center)
    self.placement_queries.append((point,center,not center));self.last_height=height
    if center:
     if struct.unpack('>2I',u.mem_read(a3,8))!=(0,3):raise ValueError('Unexpected rigorous query flags')
     u.mem_write(u.reg_read(r.UC_PPC_REG_5),struct.pack('>f',height));u.reg_write(r.UC_PPC_REG_3,int(hit))
    else:
     if u.reg_read(r.UC_PPC_REG_5)!=1:raise ValueError('Original did not prefer road')
     u.mem_write(a3+48,struct.pack('>I',0x80000000 if hit else 0))
   elif pc==0x80308da0:self.putfloating(1,self.last_height)
   u.reg_write(r.UC_PPC_REG_PC,u.reg_read(r.UC_PPC_REG_LR));return
  if pc in (0x80239884,0x80232198):
   # Allocator/grid registration are observed interface boundaries, excluded
   # from numeric comparisons. Their handles are not interpreted as physics.
   u.reg_write(self.reg.UC_PPC_REG_3,0);u.reg_write(self.reg.UC_PPC_REG_PC,u.reg_read(self.reg.UC_PPC_REG_LR));return
  if pc==0x80314950:
   r=self.reg;address=u.reg_read(r.UC_PPC_REG_3);value=u.reg_read(r.UC_PPC_REG_4)&255;n=u.reg_read(r.UC_PPC_REG_5)
   if n>64 or not 0x7000f000<=address<0x70010000:raise ValueError('Unexpected original memset')
   u.mem_write(address,bytes([value])*n);u.reg_write(r.UC_PPC_REG_PC,u.reg_read(r.UC_PPC_REG_LR));return
  super()._hook(u,pc,size,data)
 def prepare(self):
  self.pair1={};self.instructions=0;self.u.mem_write(0x7000f000,bytes(4096));r=self.reg
  self.u.reg_write(r.UC_PPC_REG_1,0x7000fc00);self.u.reg_write(r.UC_PPC_REG_LR,0x6000fff0)
 def matrix(self,forward,up=None):
  self.prepare();u=self.u;r=self.reg
  u.mem_write(0x60010000,struct.pack('>3f',*forward))
  if up is not None:u.mem_write(0x60010010,struct.pack('>3f',*up))
  u.reg_write(r.UC_PPC_REG_3,0x60010100);u.reg_write(r.UC_PPC_REG_4,0x60010000);u.reg_write(r.UC_PPC_REG_5,0 if up is None else 0x60010010)
  u.emu_start(0x80278a30,0x6000fff0,count=3000,timeout=200000)
  if u.reg_read(r.UC_PPC_REG_PC)!=0x6000fff0:raise ValueError('Matrix budget exceeded')
  return struct.unpack('>16f',u.mem_read(0x60010100,64))
 def model_offset(self,extra):
  """Unmodified OnLoaded signed-short conversion, not source art bounds."""
  self.prepare();u=self.u;r=self.reg
  u.mem_write(0x60010000,bytes(64));u.mem_write(0x60010018,struct.pack('>3h',*extra))
  u.mem_write(0x60011000,bytes(0x400));u.mem_write(0x60011044,struct.pack('>I',0x60012000))
  u.reg_write(r.UC_PPC_REG_3,0x60010000);u.reg_write(r.UC_PPC_REG_31,0x60011000)
  u.emu_start(0x802d21dc,0x802d2274,count=1000,timeout=200000)
  if u.reg_read(r.UC_PPC_REG_PC)!=0x802d2274:raise ValueError('Model offset window exceeded budget')
  return struct.unpack('>3f',u.mem_read(0x60011048,12))
 def render_matrix(self,body_matrix,offset):
  """Original conversion and pose-copy/offset window, before epilogue.
  Ancillary render velocity history before645C is deliberately not executed.
  """
  self.prepare();u=self.u;r=self.reg
  u.mem_write(0x60010000,struct.pack('>16f',*body_matrix))
  u.reg_write(r.UC_PPC_REG_3,0x60010100);u.reg_write(r.UC_PPC_REG_4,0x60010000)
  u.emu_start(0x8005d548,0x6000fff0,count=1000,timeout=200000)
  if u.reg_read(r.UC_PPC_REG_PC)!=0x6000fff0:raise ValueError('Bond conversion window exceeded budget')
  u.mem_write(0x60011000,bytes(0x400));u.mem_write(0x60011034,struct.pack('>I',0x60010100))
  u.mem_write(0x7000fc08,struct.pack('>4f',*offset,0))
  u.reg_write(r.UC_PPC_REG_31,0x60011000);u.reg_write(r.UC_PPC_REG_28,0x7000fc08)
  u.emu_start(0x802d645c,0x802d64a8,count=3000,timeout=200000)
  if u.reg_read(r.UC_PPC_REG_PC)!=0x802d64a8:raise ValueError('BuildRenderMatrix pose window exceeded budget')
  return struct.unpack('>16f',u.mem_read(0x60011314,64))
 def terrain_fit(self,points,local_average):
  self.prepare();u=self.u;r=self.reg;sp=0x7000fc00
  for i,p in enumerate(points):u.mem_write(sp+0xc8+16*i,struct.pack('>4f',*p,0))
  u.mem_write(sp+0x108,struct.pack('>4f',*local_average,0))
  u.mem_write(sp+0x48,struct.pack('>16f',1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1))
  u.reg_write(r.UC_PPC_REG_21,sp+0x38)
  u.emu_start(0x80213db8,0x80213f10,count=5000,timeout=200000)
  if u.reg_read(r.UC_PPC_REG_PC)!=0x80213f10:raise ValueError('Terrain fit budget exceeded')
  return struct.unpack('>3f',u.mem_read(sp+0x38,12)),struct.unpack('>16f',u.mem_read(sp+0x48,64))
 def body_result(self):
  from vehicle_rigid_body_reference import State
  b=bytes(self.u.mem_read(0x60002000,176));o=bytes(self.u.mem_read(0x60001000,0x140));s=State()
  for name,at,n in [('quaternion',0,4),('position',16,3),('velocity',32,3),('angular_velocity',48,3),
   ('inertia',64,3),('force',80,3),('torque',96,3),('orientation',112,16)]:getattr(s,name)[:]=struct.unpack_from('>'+str(n)+'f',b,at)
  s.inverse_mass=struct.unpack_from('>f',b,60)[0];s.status=b[93];s.flags=struct.unpack_from('>H',b,28)[0]
  s.local_cg[:]=struct.unpack_from('>3f',o,0x100);s.world_inverse_inertia[:]=struct.unpack_from('>16f',o,0xa0)
  return s,dict(status_previous=struct.unpack_from('>H',b,30)[0],levers=b[92],radius=struct.unpack_from('>f',b,108)[0],dimension=struct.unpack_from('>3f',o,0xf0))
 def construct(self,p):
  self.prepare();u=self.u;r=self.reg;owner=bytearray(0x140);body=bytes([0xa5])*176;param=bytearray(0x40);spec=bytearray(0x110)
  struct.pack_into('>I',owner,0x88,0x60001130);struct.pack_into('>I',owner,0x130,0x60002000)
  struct.pack_into('>I',owner,0x94,0x60011000);struct.pack_into('>I',owner,0x118,p.simable_type)
  struct.pack_into('>3f',spec,0x90,*p.local_cg);struct.pack_into('>3f',spec,0x10,*p.drag);struct.pack_into('>3f',spec,0x60,*p.angular_drag)
  at=0x60010200
  for offset,values in [(16,p.position),(20,p.velocity),(24,p.angular_velocity),(28,p.matrix),(36,p.physical.inertia),(40,p.physical.halfextent)]:
   struct.pack_into('>I',param,offset,at);u.mem_write(at,struct.pack('>'+str(len(values))+'f',*values));at+=64
  struct.pack_into('>f',param,32,p.physical.mass);struct.pack_into('>I',param,44,int(p.active))
  u.mem_write(0x60001000,bytes(owner));u.mem_write(0x60002000,body);u.mem_write(0x60010000,bytes(param));u.mem_write(0x60011000,bytes(spec))
  u.mem_write(0x7000fc54,struct.pack('>I',0x60001100))
  for reg,v in [(r.UC_PPC_REG_31,0x60001000),(r.UC_PPC_REG_25,0x60010000),(r.UC_PPC_REG_29,0x803f0000),(r.UC_PPC_REG_27,0x803eb37c),(r.UC_PPC_REG_28,0)]:u.reg_write(reg,v)
  u.emu_start(0x80232e74,0x8023323c,count=10000,timeout=200000)
  if u.reg_read(r.UC_PPC_REG_PC)!=0x8023323c:raise ValueError('Constructor window exceeded budget')
  s,extra=self.body_result();s.flags|=0x200 # Source final registration instruction802332B0; registry omitted.
  return s,extra
 def place(self,state,typ,matrix,position):
  self.prepare();u=self.u;r=self.reg;owner=bytearray(0x140);body=bytearray(176)
  struct.pack_into('>I',owner,0x88,0x60001130);struct.pack_into('>I',owner,0x130,0x60002000)
  struct.pack_into('>16f',owner,0xa0,*state.world_inverse_inertia);struct.pack_into('>3f',owner,0x100,*state.local_cg);struct.pack_into('>I',owner,0x118,typ)
  struct.pack_into('>I',owner,0x50,0x60011000);vtable=bytearray(0x100)
  struct.pack_into('>h2xI',vtable,0xf0,-0x4c,0x802337f0)
  for name,at in [('quaternion',0),('position',16),('velocity',32),('angular_velocity',48),('inertia',64),('force',80),('torque',96),('orientation',112)]:
   x=getattr(state,name);struct.pack_into('>'+str(len(x))+'f',body,at,*x)
  struct.pack_into('>f',body,60,state.inverse_mass);struct.pack_into('>H',body,28,state.flags);body[93]=state.status
  u.mem_write(0x60001000,bytes(owner));u.mem_write(0x60002000,bytes(body));u.mem_write(0x60011000,bytes(vtable))
  u.mem_write(0x60010000,struct.pack('>16f',*matrix));u.mem_write(0x60010100,struct.pack('>3f',*position))
  for reg,v in [(r.UC_PPC_REG_3,0x60001000),(r.UC_PPC_REG_4,0x60010000),(r.UC_PPC_REG_5,0x60010100)]:u.reg_write(reg,v)
  u.emu_start(0x802346c8,0x802347a0,count=10000,timeout=200000)
  if u.reg_read(r.UC_PPC_REG_PC)!=0x802347a0:raise ValueError('PlaceObject window exceeded budget')
  return self.body_result()
 def placement(self,p,height_provider):
  """Original source arithmetic with only actual interface boundary results
  supplied: rigid-body getters, world face/height lookup and GetTunings.
  Actual GetWheelLocalPos, GuessCompression and GetRideHeight execute in PPC.
  Stops before PlaceObject/behavior/event callbacks, returning their real pose.
  """
  self.prepare();u=self.u;r=self.reg;sp=0x7000fc00
  self.placement_input=p;self.height_provider=height_provider;self.placement_queries=[]
  vehicle=bytearray(0x200);body=bytearray(16);suspension=bytearray(0x1d0);vtable=bytearray(0x200);svtable=bytearray(0xe0);layout=bytearray(0x50)
  struct.pack_into('>I',vehicle,0xf4,0x60001000);struct.pack_into('>I',vehicle,0xf8,0x60011000 if p.has_suspension else 0)
  struct.pack_into('>I',body,4,0x60013000)
  for slot,target in [(0xa4,0x60018000),(0xcc,0x60018004),(0xd4,0x60018004),(0x134,0x60018008),(0x3c,0x6001800c),(0x1a4,0x60018010)]:struct.pack_into('>I',vtable,slot,target)
  struct.pack_into('>I',suspension,4,0x60014000);struct.pack_into('>I',suspension,0x7c,0x60015000);struct.pack_into('>I',suspension,0x4c,0x60001000)
  for slot,target in [(0x2c,0x80268e28),(0x64,0x802440a4),(0xd4,0x80247930)]:struct.pack_into('>I',svtable,slot,target)
  for w in range(4):
   struct.pack_into('>I',suspension,0x1bc+w*4,0x60017000+w*128);u.mem_write(0x6001706c+w*128,struct.pack('>3f',*p.wheel_local[w]))
  struct.pack_into('>2f',layout,0x18,*p.ride);struct.pack_into('>2f',layout,0x38,*p.spring)
  for at,data in [(0x60002000,vehicle),(0x60001000,body),(0x60011000,suspension),(0x60013000,vtable),(0x60014000,svtable),(0x60015000,layout)]:u.mem_write(at,bytes(data))
  u.mem_write(0x60010000,struct.pack('>3f',*p.position));u.mem_write(0x60010010,struct.pack('>3f',*p.forward));u.mem_write(0x6001600c,struct.pack('>f',p.tuning_ride))
  regs={31:0x60002000,25:0x60010000,20:0x60010010,23:0x60001000,26:sp+0x48,21:sp+0x38,14:sp+0x48,18:0x803f0000,22:0x803eb37c,19:1,24:0x6000202c,29:sp+0x38,28:sp+8,27:0}
  for reg,value in regs.items():u.reg_write(r.UC_PPC_REG_0+reg,value)
  try:
   u.emu_start(0x802139e4,0x80213f10,count=20000,timeout=200000)
   if u.reg_read(r.UC_PPC_REG_PC)!=0x80213f10:raise ValueError('Source placement budget exceeded')
   return dict(position=struct.unpack('>3f',u.mem_read(sp+0x38,12)),matrix=struct.unpack('>16f',u.mem_read(sp+0x48,64)),grounded=bool(u.reg_read(r.UC_PPC_REG_19)),queries=self.placement_queries)
  finally:del self.placement_input
