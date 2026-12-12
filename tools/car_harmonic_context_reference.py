#!/usr/bin/env python3
"""Check native local harmonic context against original elCloneLightContext."""
import argparse
import ctypes as C
import hashlib
import json
from pathlib import Path
import random
import struct
import subprocess
import tempfile
from map_recovery_contact_reference import OriginalContactReference
from vehicle_dolphin_frsqrte import DolphinFrsqrteReference
from vehicle_ppc_reference import DOL_SHA256
from car_harmonic_reference import Context,f32
ROOT=Path(__file__).resolve().parents[1]

class ContextReference(OriginalContactReference):
 def __init__(self,raw,sqrt):
  super().__init__(raw,sqrt)
  self.extra_allowed=((0x800f960c,0x800f99c4),(0x800f9f64,0x800f9fbc),(0x8010b704,0x8010b758),(0x8005e090,0x8005e0c8),(0x8010ab58,0x8010abcc),(0x80329e5c,0x80329ea0),(0x80329fa4,0x8032a008),(0x80060c54,0x80060d28))
  self.libm=C.CDLL('libm.so.6');self.libm.fmaf.argtypes=[C.c_float]*3;self.libm.fmaf.restype=C.c_float
  self.libm.fma.argtypes=[C.c_double]*3;self.libm.fma.restype=C.c_double
 def _hook(self,u,address,size,data):
  from unicorn import ppc_const as r
  if not any(a<=address<b for a,b in self.extra_allowed):raise ValueError(f'Context reference escaped {address:08x}')
  w=struct.unpack('>I',bytes(u.mem_read(address,4)))[0];op=w>>26
  d,a,b,c=((w>>i)&31 for i in(21,16,11,6));short=(w>>1)&31
  if op==59:
   fa,fb,fc=self.floating(a),self.floating(b),self.floating(c)
   if short==18:v=f32(fa/fb)
   elif short==20:v=f32(fa-fb)
   elif short==21:v=f32(fa+fb)
   elif short==25:v=f32(fa*fc)
   elif short==29:v=f32(self.libm.fma(fa,fc,fb))
   elif short==30:v=-f32(self.libm.fma(fa,fc,-fb))
   else:raise ValueError(('Unsupported scalar single',hex(w)))
   self.putpair(d,(v,v));u.reg_write(r.UC_PPC_REG_PC,address+4);return
  if op==4 and short in(14,15,28,29):
   pa,pb,pc=self.pair(a),self.pair(b),self.pair(c)
   values=tuple(self.libm.fmaf(pa[i],pc[i if short in(28,29)else short-14],-pb[i]if short==28 else pb[i])for i in range(2))
   self.putpair(d,values);u.reg_write(r.UC_PPC_REG_PC,address+4);return
  return super()._hook(u,address,size,data)
 def local(self,world,model,camera,frontend):
  from unicorn import ppc_const as r
  u=self.u;self.pair1={}
  raw=struct.pack('>I32f',world.type,*world.colour,*world.direction)+bytes(64)+struct.pack('>4f',*world.eye)+bytes(80)
  u.mem_write(0x60000100,bytes(292));u.mem_write(0x60000300,raw)
  u.mem_write(0x60000500,struct.pack('>16f',*model));u.mem_write(0x60000600,struct.pack('>3f',*camera));u.mem_write(0x8047ff04,struct.pack('>I',3 if frontend else 6))
  for reg,value in((r.UC_PPC_REG_1,0x7000ff00),(r.UC_PPC_REG_3,0x60000100),(r.UC_PPC_REG_4,0x60000500),(r.UC_PPC_REG_5,0),(r.UC_PPC_REG_6,0x60000600),(r.UC_PPC_REG_7,0),(r.UC_PPC_REG_8,0x60000300),(r.UC_PPC_REG_LR,0x6000fff0)):u.reg_write(reg,value)
  u.emu_start(0x800f9f64,0x6000fff0,count=4096,timeout=1000000)
  if u.reg_read(r.UC_PPC_REG_PC)!=0x6000fff0:raise ValueError('Context call budget exceeded')
  out=bytes(u.mem_read(0x60000100,292))
  return out[4:132]+out[196:212]+out[:4]

def verify(a):
 with tempfile.TemporaryDirectory()as td,DolphinFrsqrteReference(a.dolphin)as sqrt:
  binary=Path(td)/'context.so'
  subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-pedantic','-ffp-contract=off','-shared','-fPIC','-I'+str(ROOT/'include'),str(ROOT/'source_bmw/mw_car_harmonic_context.c'),str(ROOT/'source_bmw/mw_gekko_math.c'),'-lm','-o',str(binary)],check=True)
  lib=C.CDLL(str(binary));lib.mw_car_harmonic_local_context.argtypes=[C.POINTER(Context),C.POINTER(Context),C.POINTER(C.c_float),C.POINTER(C.c_float),C.c_bool];lib.mw_car_harmonic_local_context.restype=C.c_bool
  ref=ContextReference(a.dol.read_bytes(),sqrt);rng=random.Random(0x800f9f64);fixtures=[]
  for i in range(a.cases):
   world=Context((C.c_float*16)(*[rng.uniform(-1,2)for _ in range(16)]),(C.c_float*16)(*[rng.uniform(-1,1)for _ in range(16)]),(C.c_float*4)(0,0,0,1),i%4)
   model=(C.c_float*16)(*[rng.uniform(-1,1)for _ in range(16)])
   model[12],model[13],model[14]=[rng.uniform(-1000,1000)for _ in range(3)]
   camera=(C.c_float*3)(*[model[12+j]+rng.uniform(-20,20)for j in range(3)])
   if i%16==0:camera[:]=model[12:15]
   if i%16==1:camera[:]=[model[12+j]+0.01 for j in range(3)]
   result=Context();assert lib.mw_car_harmonic_local_context(C.byref(result),C.byref(world),model,camera,bool(i%2))
   source=ref.local(world,model,camera,bool(i%2));native=struct.pack('>36fI',*result.colour,*result.direction,*result.eye,result.type)
   if native!=source:
    diffs=[(j,struct.unpack_from('>f',native,j)[0],struct.unpack_from('>f',source,j)[0])for j in range(0,144,4)if native[j:j+4]!=source[j:j+4]]
    raise ValueError(f'Context case {i}: {diffs}')
   fixtures.append(bytes(world)+bytes(model)+bytes(camera)+struct.pack('<I',i%2)+bytes(result))
  packet=struct.pack('<4sII',b'NHC1',a.cases,len(fixtures[0]))+b''.join(fixtures)
  a.destination.mkdir(parents=True,exist_ok=True);(a.destination/'context-verification.nhc').write_bytes(packet)
  report=dict(dol_sha256=DOL_SHA256,cases=a.cases,matched=True,native_fixture_sha256=hashlib.sha256(packet).hexdigest(),limits=['Only harmonic-consumed colour/direction/eye/type outputs compared; unused EnvMapMatrix is outside this API','Source transpose rotation is preserved, including arbitrary finite basis inputs; no generic inverse substitute'])
  (a.destination/'context-verification.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--dol',type=Path,required=True);p.add_argument('--dolphin',type=Path,required=True);p.add_argument('--destination',type=Path,required=True);p.add_argument('--cases',type=int,default=1024)
 verify(p.parse_args())
