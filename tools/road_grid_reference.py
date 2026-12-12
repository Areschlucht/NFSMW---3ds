#!/usr/bin/env python3
"""Compare original WGrid construction and complete radius/box cell queries."""
import argparse,ctypes as C,hashlib,json,random,struct,subprocess,tempfile
from pathlib import Path
from build_original_road_grid import build
from map_recovery_contact_reference import OriginalContactReference
from vehicle_ppc_reference import DOL_SHA256
ROOT=Path(__file__).resolve().parents[1]
class Grid(C.Structure):
 _fields_=[('data',C.c_void_p),('bytes',C.c_size_t),('columns_x',C.c_uint32),('rows_z',C.c_uint32),('cell_count',C.c_uint32),('node_count',C.c_uint32)]
Vector=C.c_float*3
class Reference(OriginalContactReference):
 def __init__(self,raw,header):
  if hashlib.sha256(raw).hexdigest()!=DOL_SHA256:raise ValueError('Unexpected original executable')
  super().__init__(raw,None);self.extra_allowed+=((0x802f5864,0x802f5918),(0x802f5c9c,0x802f5ff8))
  self.constructing=True;u=self.u;r=__import__('unicorn.ppc_const',fromlist=[''])
  self.reg=r;u.mem_write(0x60003000,header[:16]);u.mem_write(0x60002000,bytes(36))
  rows,cols=struct.unpack_from('>2I',header,24);self.allocation=rows*cols*4
  for n,v in ((1,0x7000ff00),(3,0x60002000),(4,0x60003000),(5,rows),(6,cols)):
   u.reg_write(r.UC_PPC_REG_0+n,v)
  self.putfloating(1,struct.unpack_from('>f',header,16)[0]);u.reg_write(r.UC_PPC_REG_LR,0x6000fff0)
  u.emu_start(0x802f5864,0x6000fff0,count=200000,timeout=1000000)
  assert u.reg_read(r.UC_PPC_REG_PC)==0x6000fff0 and bytes(u.mem_read(0x60002000,32))==header
  assert bytes(u.mem_read(0x60010000,self.allocation))==bytes(self.allocation)
  self.constructing=False
 def _hook(self,u,pc,size,user):
  if pc==0x8006261c:
   assert self.constructing and u.reg_read(self.reg.UC_PPC_REG_3)==self.allocation and u.reg_read(self.reg.UC_PPC_REG_4)==0
   u.reg_write(self.reg.UC_PPC_REG_3,0x60010000);u.reg_write(self.reg.UC_PPC_REG_PC,u.reg_read(self.reg.UC_PPC_REG_LR));return
  return super()._hook(u,pc,size,user)
 def query(self,minimum,maximum=None,radius=0):
  u=self.u;r=self.reg;self.instructions=0;self.pair1={}
  point=struct.pack('>3f',*minimum) if maximum is None else struct.pack('>4f4f',*minimum,0,*maximum,0)
  u.mem_write(0x60003000,point);u.mem_write(0x60001000,struct.pack('>4I',0x60004000,441,0,0));u.mem_write(0x60004000,bytes(441*4))
  for n,v in ((1,0x7000ff00),(3,0x60002000),(4,0x60003000),(5,0x60001000)):
   u.reg_write(r.UC_PPC_REG_0+n,v)
  self.putfloating(1,radius);u.reg_write(r.UC_PPC_REG_LR,0x6000fff0)
  u.emu_start(0x802f5c9c if maximum is None else 0x802f5cf8,0x6000fff0,count=100000,timeout=1000000)
  assert u.reg_read(r.UC_PPC_REG_PC)==0x6000fff0
  n=struct.unpack('>I',u.mem_read(0x60001008,4))[0];assert n<=441
  return list(struct.unpack('>'+str(n)+'I',u.mem_read(0x60004000,n*4)))
def verify(a):
 data=a.grid.read_bytes();rebuilt,source=build(a.l2ra)
 if rebuilt!=data:raise ValueError('Private grid differs from original source arrays')
 rng=random.Random(0x2f5cf8);out=(C.c_uint32*441)();coverage=dict(radius=0,box=0,empty=0,nonempty=0,source_references=0)
 with tempfile.TemporaryDirectory() as td:
  so=Path(td)/'grid.so';subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-fno-fast-math','-ffp-contract=off','-shared','-fPIC','-I'+str(ROOT/'include'),str(ROOT/'source_bmw/mw_original_road_grid.c'),'-lm','-o',str(so)],check=True)
  lib=C.CDLL(str(so));lib.mw_original_road_grid_open.argtypes=[C.POINTER(Grid),C.c_void_p,C.c_size_t];lib.mw_original_road_grid_open.restype=C.c_bool
  lib.mw_original_road_grid_find.argtypes=[C.POINTER(Grid),C.POINTER(C.c_float),C.c_float,C.POINTER(C.c_uint32),C.c_size_t,C.POINTER(C.c_size_t)];lib.mw_original_road_grid_find.restype=C.c_bool
  lib.mw_original_road_grid_box.argtypes=[C.POINTER(Grid),C.POINTER(C.c_float),C.POINTER(C.c_float),C.POINTER(C.c_uint32),C.c_size_t,C.POINTER(C.c_size_t)];lib.mw_original_road_grid_box.restype=C.c_bool
  lib.mw_original_road_grid_segments.argtypes=[C.POINTER(Grid),C.c_uint32,C.POINTER(C.c_void_p),C.POINTER(C.c_uint32)];lib.mw_original_road_grid_segments.restype=C.c_bool
  raw=C.create_string_buffer(data);grid=Grid();assert lib.mw_original_road_grid_open(C.byref(grid),raw,len(data))
  ref=Reference(a.dol.read_bytes(),data[64:96]);origin=struct.unpack_from('>4f',data,64)
  for i in range(a.cases):
   position=Vector(rng.uniform(-9000,6000),rng.uniform(-1000,1000),rng.uniform(-5000,9000))
   if i%4==0:position[:]=[origin[0]+(i%94)*64,0,origin[2]+(i%105)*64]
   radius=C.c_float(25 if i%3==0 else rng.uniform(-1500,1500)).value
   count=C.c_size_t(999);expected=ref.query(position,radius=radius)
   assert lib.mw_original_road_grid_find(C.byref(grid),position,radius,out,441,C.byref(count))
   assert list(out[:count.value])==expected,(i,'radius',list(position),radius,expected,list(out[:count.value]))
   coverage['radius']+=1
   maximum=Vector(*(position[j]+rng.uniform(-2500,2500) for j in range(3)))
   expected=ref.query(position,maximum);count.value=999
   assert lib.mw_original_road_grid_box(C.byref(grid),position,maximum,out,441,C.byref(count))
   assert list(out[:count.value])==expected,(i,'box',expected,list(out[:count.value]))
   coverage['box']+=1
  for cell in range(grid.cell_count):
   refs=C.c_void_p();count=C.c_uint32(999)
   assert lib.mw_original_road_grid_segments(C.byref(grid),cell,C.byref(refs),C.byref(count))
   at=struct.unpack_from('<I',data,128+cell*4)[0]
   if not at:assert not refs.value and count.value==0;coverage['empty']+=1
   else:
    n=data[at+11];off=struct.unpack_from('>H',data,at+18)[0]
    assert count.value==n and C.string_at(refs,n*4)==data[at+20+off:at+20+off+n*4]
    coverage['nonempty']+=1;coverage['source_references']+=n
 report=dict(source_dol_sha256=DOL_SHA256,source_l2ra_sha256=source['source_sha256'],original_grid_constructor=1,complete_original_cell_query_calls=a.cases*2,mismatches=0,coverage=coverage,
   limits=['Original allocator is an explicit supplied memory boundary; original constructor and radius/box query execute unchanged','Source fctiwz nonfinite/indefinite conversion is rejected by native API','Dynamic object-list updates and full segment-overlap FindNodes overload are separate'])
 a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_text(json.dumps(report,indent=2)+'\n');return report
if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__)
 for name in ('dol','l2ra','grid','output'):p.add_argument('--'+name,type=Path,required=True)
 p.add_argument('--cases',type=int,default=4096);a=p.parse_args();print(json.dumps(verify(a),indent=2))
