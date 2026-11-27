#!/usr/bin/env python3
"""Unchanged source RBGrid Add/Remove/Update metadata and oriented pair order."""
import argparse,ctypes as C,json,random,struct,subprocess,tempfile
from pathlib import Path
from vehicle_object_react_reference import Ref,ROOT
from vehicle_dolphin_frsqrte import DolphinFrsqrteReference
class Input(C.Structure):_fields_=[(n,C.c_uint32)for n in ['index','status','flags','no_object','primitives']]+[('p',C.c_float*3),('radius',C.c_float)]
class Pair(C.Structure):_fields_=[('a',C.c_uint8),('b',C.c_uint8)]
class Result(C.Structure):_fields_=[('pairs',C.c_size_t),('x',C.c_uint),('z',C.c_uint),('x_axis',C.c_bool)]
class GridReference(Ref):
 POOL=0x8048a1a8;HEADS=0x8041f1ac;LIST=0x80487c68
 def __init__(self,*args):
  super().__init__(*args);self.extra_allowed+=((0x80232198,0x80232794),(0x80239018,0x80239064),(0x80239134,0x8023984c),(0x802672d4,0x80267438));self.active=set();self.u.mem_map(0x60030000,0x30000);self.u.mem_write(self.POOL,bytes(64*108));self.u.mem_write(self.HEADS,bytes(8))
 def _hook(self,u,pc,size,data):
  r=self.reg
  if pc in [0x6000a000,0x6000a100,0x80087748]:u.reg_write(r.UC_PPC_REG_PC,u.reg_read(r.UC_PPC_REG_LR));return
  if pc==0x802380f4:
   self.pairs.append(tuple((u.reg_read(r.UC_PPC_REG_3+k)-0x60010000)//0x400 for k in [0,1]));u.reg_write(r.UC_PPC_REG_PC,u.reg_read(r.UC_PPC_REG_LR));return
  super()._hook(u,pc,size,data)
 def update(self,inputs):
  u=self.u;present={v.index for v in inputs}
  for i in sorted(self.active-present):
   owner=0x60010000+i*0x400;grid=struct.unpack('>I',u.mem_read(owner+0x110,4))[0]
   if grid:self.call(0x80232768,[grid])
   u.mem_write(owner+0x110,bytes(4))
  vt=bytearray(0x200)
  for offset,fn in [(0x60,0x6000a000),(0x68,0x6000a100),(0xb0,0x80239018)]:struct.pack_into('>II',vt,offset,0,fn)
  u.mem_write(0x60050000,bytes(vt));owners=[0x60010000+v.index*0x400 for v in inputs]
  u.mem_write(self.LIST,struct.pack('>2I',owners[0]+0x74 if owners else self.LIST,owners[-1]+0x74 if owners else self.LIST))
  for k,v in enumerate(inputs):
   owner=owners[k];oldgrid=bytes(u.mem_read(owner+0x110,4))if v.index in self.active else bytes(4);raw=bytearray(0x140);struct.pack_into('>I',raw,0x14,0x60050000);struct.pack_into('>II',raw,0x74,owners[k+1]+0x74 if k+1<len(owners)else self.LIST,owners[k-1]+0x74 if k else self.LIST);struct.pack_into('>I',raw,0x88,owner+0x300);struct.pack_into('>I',raw,0x94,0x60040000+v.index*0x200);raw[0x110:0x114]=oldgrid;struct.pack_into('>fI',raw,0x128,v.radius,v.primitives);u.mem_write(owner,bytes(raw));u.mem_write(owner+0x300,struct.pack('>I',0x60030000+v.index*0x100));body=bytearray(0xc0);struct.pack_into('>3f',body,0x10,*v.p);struct.pack_into('>H',body,0x1c,v.flags);body[0x5d]=v.status;body[0x5e]=v.index;u.mem_write(0x60030000+v.index*0x100,bytes(body));params=bytearray(0x110);struct.pack_into('>I',params,0x10c,v.no_object);u.mem_write(0x60040000+v.index*0x200,bytes(params))
  if getattr(self,'constructor_registration',False):
   for v in inputs:
    if v.index not in self.active:
     owner=0x60010000+v.index*0x400;grid=self.call(0x80232198,[v.index,owner,0x60030000+v.index*0x100+0x10],v.radius);u.mem_write(owner+0x110,struct.pack('>I',grid))
  self.active=present;self.pairs=[]
  try:self.call(0x80239134,[],.016)
  except Exception as e:raise ValueError(('source grid frame',len(inputs),hex(u.reg_read(self.reg.UC_PPC_REG_PC))))from e
  flags=[struct.unpack('>H',u.mem_read(0x60030000+v.index*0x100+0x1c,2))[0]for v in inputs]
  axes=[]
  for axis in range(2):
   node=struct.unpack('>I',u.mem_read(self.HEADS+axis*4,4))[0];order=[]
   while node:
    slot=(node-self.POOL)//108;offset=(node-self.POOL)%108;order.append((slot,offset in [0x18,0x4c]));node=struct.unpack('>I',u.mem_read(node+4,4))[0]
    if len(order)>128:raise ValueError('Source endpoint cycle')
   axes.append(order)
  return self.pairs,flags,axes
WRAPPER=r'''
#include "mw_body_object_grid.h"
#include <stdlib.h>
typedef struct {unsigned index,status,flags,no_object,primitives;float p[3],radius;} Input;
typedef struct {MwBodyObjectGrid grid;MwBodyObjectOwner owners[64];MwOriginalRigidBody bodies[64];MwVehicleBodySpec specs[64];MwBodyGroundGeometry geometry[64];MwBodyObjectActor actors[64];bool known[64],constructors;} Context;
void *create(int constructors){Context*c=calloc(1,sizeof(*c));if(c){mw_body_object_grid_init(&c->grid);c->constructors=constructors!=0;}return c;}
void release(void*p){free(p);}
int step(void *ptr,const Input *in,unsigned count,MwBodyObjectGridPair*out,unsigned cap,MwBodyObjectGridResult*r,unsigned*flags,int*orders){
 Context*c=ptr;MwBodyObjectGridBody entries[64]={0};bool present[64]={0};
 for(unsigned k=0;k<count;k++){unsigned i=in[k].index;MwBodyObjectOwner*o=c->owners+i;MwOriginalRigidBody*b=c->bodies+i;b->status=in[k].status;b->flags=in[k].flags;for(unsigned j=0;j<3;j++)b->position[j]=in[k].p[j];c->specs[i].no_object_collisions=in[k].no_object;c->geometry[i].primitive_radius=in[k].radius;c->geometry[i].primitive_count=in[k].primitives;c->actors[i].geometry=c->geometry+i;o->body=b;o->spec=c->specs+i;o->entity_id=i+1;entries[k]=(MwBodyObjectGridBody){i,o,c->actors+i};present[i]=true;if(c->constructors&&!c->known[i]){int rc=mw_body_object_grid_register(&c->grid,i,o,c->actors+i,in[k].p,in[k].radius);if(rc)return rc;}}
 for(unsigned i=0;i<64;i++)c->known[i]=present[i];
 int rc=mw_body_object_grid_update(&c->grid,entries,count,out,cap,r);if(rc)return rc;
 for(unsigned k=0;k<count;k++)flags[k]=c->bodies[in[k].index].flags;
 for(unsigned axis=0;axis<2;axis++){unsigned at=axis*129;for(int n=c->grid.heads[axis];n>=0;n=c->grid.nodes[n].next)orders[at++]=n/4*2+n%2;orders[at]=-1;}
 return 0;
}
'''
def main():
 ap=argparse.ArgumentParser();ap.add_argument('--dol',type=Path,required=True);ap.add_argument('--dolphin-reference',type=Path,required=True);ap.add_argument('--frames',type=int,default=512);ap.add_argument('--constructor-registration',action='store_true');ap.add_argument('--output',type=Path,required=True);args=ap.parse_args()
 with tempfile.TemporaryDirectory()as t,DolphinFrsqrteReference(args.dolphin_reference)as est:
  p=Path(t);(p/'wrapper.c').write_text(WRAPPER);so=p/'grid.so';subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-ffp-contract=off','-shared','-fPIC','-Iinclude',str(p/'wrapper.c'),'source_bmw/mw_body_object_grid.c','-lm','-o',str(so)],cwd=ROOT,check=True);lib=C.CDLL(str(so));lib.create.restype=C.c_void_p;lib.create.argtypes=[C.c_int];lib.release.argtypes=[C.c_void_p];lib.step.argtypes=[C.c_void_p,C.POINTER(Input),C.c_uint,C.POINTER(Pair),C.c_uint,C.POINTER(Result),C.POINTER(C.c_uint),C.POINTER(C.c_int)];ctx=lib.create(int(args.constructor_registration));ref=GridReference(args.dol.read_bytes(),est);ref.constructor_registration=args.constructor_registration;rng=random.Random(0x232198);errors=[];pair_count=0
  for frame in range(args.frames):
   indices=list(range(rng.choice([0,1,2,4,8,16,32,64])));rng.shuffle(indices);items=[]
   for i in indices:
    v=Input(i,rng.choice([0,0,0,1,2]),rng.choice([0,4,8,12,0x40,0x4c,0x100]),int(rng.randrange(16)==0),rng.choice([0,1,2,3,3]));v.p[:]=[rng.randrange(-20,21)*.5,0,rng.randrange(-20,21)*.5];v.radius=rng.choice([.5,1,2,4,8]);items.append(v)
   inputs=(Input*len(items))(*items);ep,ef,eo=ref.update(items);pairs=(Pair*2016)();flags=(C.c_uint*64)();orders=(C.c_int*258)();result=Result();rc=lib.step(ctx,inputs,len(items),pairs,2016,C.byref(result),flags,orders);actual=[(p.a,p.b)for p in pairs[:result.pairs]];pair_count+=len(actual);bad=[]
   if rc:bad.append(['rc',rc])
   if actual!=ep:bad.append(['pairs',actual[:16],ep[:16]])
   if list(flags)[:len(items)]!=ef:bad.append(['flags'])
   for axis in range(2):
    actual_order=[]
    for value in orders[axis*129:(axis+1)*129]:
     if value<0:break
     actual_order.append((value//2,bool(value%2)))
    if actual_order!=eo[axis]:bad.append(['axis',axis,actual_order[:16],eo[axis][:16]])
   if bad:errors.append(dict(frame=frame,bad=bad))
  lib.release(ctx);report=dict(frames=args.frames,constructor_registration=args.constructor_registration,ordered_pairs=pair_count,mismatches=len(errors),first=errors[:3],scope='Unchanged RigidBody.Update80239134 +UpdateGrid8023971C +RBGrid.Add80232198/Remove80232768; complete ordered endpoint lists, oriented admitted pairs and all body flags across persistent registration/removal/reuse/tie/movement frames. Supplied already-integrated bodies, collision response/event consumers excluded.')
  args.output.parent.mkdir(parents=True,exist_ok=True);args.output.write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
  if errors:raise SystemExit(1)
if __name__=='__main__':main()
