#!/usr/bin/env python3
"""Generate real stock/maximum opponent ratings by running original Physics Info.
Original executable/data stay external. Endpoint attributes, instance interfaces
and bounded allocator services are explicit boundaries; arithmetic runs original.
"""
import argparse,hashlib,struct,json,zlib
from pathlib import Path
from vehicle_attributes import VehicleAttributes
from vehicle_dol import DolImage
from map_recovery_contact_reference import OriginalContactReference
from unicorn.ppc_const import *
class SourcePerformanceReference(OriginalContactReference):
 def __init__(self,raw,db):
  self.db=db
  super().__init__(raw,None);self.extra_allowed=((0x802217ec,0x802266c4),(0x80058124,0x8005812c));self.instances={};self.maximum=False;self.scratch=0x60020000
  for base,data in [(0x61000000,self.db.bin),(0x62000000,self.db.vlt)]:self.u.mem_map(base,(len(data)+4095)//4096*4096);self.u.mem_write(base,bytes(data))
  for fix in self.db.fixups:
   at=(0x61000000 if fix['stream']=='bin' else 0x62000000)+fix['offset'];self.u.mem_write(at,struct.pack('>I',0x61000000+fix['destination'] if fix['destination'] else 0))
  self.u.mem_write(0x6000e000,bytes(0x1000))
  self.extra_allowed+=((0x8022c188,0x8022c234),)
  self.u.emu_start(0x8022c188,0x8022c234,count=1000)
  self.u.mem_map(0x63000000,0x400000);self.u.mem_map(0x64000000,0x400000);self.alloc_next=0x64000000
  self.by_collection={};self.collection_address={}
  self.part_maps=[struct.unpack('>7I',self.dol.read(0x8041f080+i*28,28)) for i in range(7)]
  self.extra_allowed+=((0x80225b00,0x802266c4),(0x80042658,0x80042670),(0x800509b0,0x80050b34),(0x8005888c,0x8005894c),(0x80050f38,0x8005134c),(0x800f2ef0,0x800f2efc),(0x801d2d70,0x801d2de8),(0x8022a2d8,0x8022a350))
 def attach(self,at,row):
  self.instances[at]=row;self.u.mem_write(at,struct.pack('>IIIII',0,0x6000d000+((row['key']>>8)&0xff)*4,0x61000000+row['layout'],0,0))
 def ret(self,v=None):
  if v is not None:self.u.reg_write(UC_PPC_REG_3,v)
  self.u.reg_write(UC_PPC_REG_PC,self.u.reg_read(UC_PPC_REG_LR))
 def _hook(self,u,pc,size,data):
  if pc==0x6000fff0:u.emu_stop();return
  if pc==0x800543a8:self.ret(0x63000000);return
  if pc==0x80057fc8:
   cls=u.reg_read(UC_PPC_REG_3);key=u.reg_read(UC_PPC_REG_4)
   if (cls,key) not in self.collection_address:raise ValueError(('missingcollection',hex(cls),hex(key)))
   self.ret(self.collection_address[cls,key]);return
  if pc==0x8005691c:
   at=u.reg_read(UC_PPC_REG_3);ptr=u.reg_read(UC_PPC_REG_4);self.attach(at,self.by_collection[ptr]);self.ret(at);return
  if pc==0x80222fb0:self.maximum=True;self.ret(1);return
  if pc==0x80223ab4:self.maximum=False;self.ret();return
  if pc==0x80192a0c:
   n=u.reg_read(UC_PPC_REG_4);ptr=self.alloc_next;self.alloc_next=(ptr+n+15)&~15
   if self.alloc_next>0x64400000:raise ValueError('arena exceeded')
   u.mem_write(ptr,bytes(n));self.ret(ptr);return
  if pc==0x80192acc:self.ret();return
  if pc==0x8005e168:
   at=u.reg_read(UC_PPC_REG_3);v=u.reg_read(UC_PPC_REG_4)&255;n=u.reg_read(UC_PPC_REG_5);u.mem_write(at,bytes([v])*n);self.ret(at);return
  if pc==0x80057250:
   at=u.reg_read(UC_PPC_REG_3);key=u.reg_read(UC_PPC_REG_4);idx=u.reg_read(UC_PPC_REG_5)
   if at not in self.instances:raise ValueError(('Unknown instance',hex(at),hex(pc),hex(key)))
   row=self.instances[at]
   try:f=self.db.field_value(row,key)
   except KeyError:self.ret(0);return
   definition=self.db.classes[row['class_key']]['fields'][key];addr=(0x61000000 if f['stream']=='bin' else 0x62000000)+f['stream_offset']
   if isinstance(f['value'],dict) and 'values'in f['value']:
    vals=f['value']['values']
    if self.maximum and f['type']=='Attrib::RefSpec' and row['class_key']==0x4a97ec8f:
     m=next((m for m in self.part_maps if m[2]==key),None)
     if m is not None and self.db.field_value(row,m[3])['value']>0:idx=len(vals)-1
    if idx>=len(vals):self.ret(0);return
    addr=((addr+8+definition['alignment']-1)&-definition['alignment'])+idx*definition['size']
   self.ret(addr);return
  if pc==0x80056970:
   at=u.reg_read(UC_PPC_REG_3);ref=u.reg_read(UC_PPC_REG_4);cls,key,_=struct.unpack('>3I',bytes(u.mem_read(ref,12)))
   try:row=self.db.find(cls,key)
   except KeyError:raise ValueError(('Missing RefSpec',hex(cls),hex(key)))
   self.attach(at,row);self.ret(at);return
  if pc==0x80056ab0:self.ret();return
  if pc==0x801e9c48:self.ret(0x6000e000);return
  if pc==0x80222134:
   row=self.instances[u.reg_read(UC_PPC_REG_3)];m=self.part_maps[u.reg_read(UC_PPC_REG_4)]
   self.putfloating(1,1. if self.maximum and self.db.field_value(row,m[3])['value']>0 else 0.);self.ret();return
  return super()._hook(u,pc,size,data)
 def fetch(self,name,maximum):
  self.instances={};self.maximum=maximum;self.attach(0x60001000,self.db.find('pvehicle',name));self.pair1={};self.instructions=0
  self.u.mem_write(0x60000000,bytes(64))
  for reg,v in [(UC_PPC_REG_1,0x7000fc00),(UC_PPC_REG_3,0x60000000),(UC_PPC_REG_4,0x60001000),(UC_PPC_REG_5,0),(UC_PPC_REG_6,0),(UC_PPC_REG_LR,0x6000fff0)]:self.u.reg_write(reg,v)
  self.u.emu_start(0x8022525c,0x6000fff0,count=1000000,timeout=2000000)
  return struct.unpack('>3f',bytes(self.u.mem_read(0x60000000,12)))

 def call(self,pc,r3=0,r4=0,count=20000000):
  self.pair1={};self.instructions=0
  for r,v in [(UC_PPC_REG_1,0x7000fc00),(UC_PPC_REG_3,r3),(UC_PPC_REG_4,r4),(UC_PPC_REG_LR,0x6000fff0)]:self.u.reg_write(r,v)
  self.u.emu_start(pc,0x6000fff0,count=count,timeout=0)
  if self.u.reg_read(UC_PPC_REG_PC)!=0x6000fff0:raise ValueError('call budget exceeded')
  return self.u.reg_read(UC_PPC_REG_3)
 def initialize(self):
  u=self.u;cl=0x63000000;priv=0x63000100;table=0x63001000;capacity=self.db.classes[0x4a97ec8f]['reserve']
  u.mem_write(cl,struct.pack('>III',0x4a97ec8f,0,priv));u.mem_write(priv,bytes(64));u.mem_write(priv+0x1c,struct.pack('>4I',table,capacity,0,0))
  for i in range(capacity):u.mem_write(table+i*12,struct.pack('>3I',0,table+i*12,0))
  for i,((cls,key),row) in enumerate(self.db.collections.items()):
   ptr=0x63004000+i*64;self.by_collection[ptr]=row;self.collection_address[cls,key]=ptr;u.mem_write(ptr,bytes(64));u.mem_write(ptr+0x20,struct.pack('>I',key))
   if cls==0x4a97ec8f:self.call(0x80050f38,cl,ptr)
  sentinel=0x643f0000;u.mem_write(sentinel,struct.pack('>3I',sentinel,sentinel,0));u.mem_write(0x80484e60,struct.pack('>2I',0,sentinel))
  self.call(0x80225df4,count=50000000)
  limits=struct.unpack('>6f',bytes(u.mem_read(0x80484e48,24)))
  ptr=struct.unpack('>I',bytes(u.mem_read(sentinel,4)))[0];out=[]
  while ptr!=sentinel:
   data=bytes(u.mem_read(ptr+8,44));key=struct.unpack_from('>I',data,36)[0];out.append({'key':'%08x'%key,'name':self.db.label(key),'stats':struct.unpack_from('>3f',data),'stock':struct.unpack_from('>3f',data,12),'maximum':struct.unpack_from('>3f',data,24)})
   ptr=struct.unpack('>I',bytes(u.mem_read(ptr,4)))[0]
   if len(out)>256:raise ValueError('cache exceeded')
  return out,limits,self.instructions

def build(a):
 from vehicle_ppc_reference import DOL_SHA256
 from vehicle_verify_original import ATTR_SHA
 raw=a.dol.read_bytes();attributes=a.attributes.read_bytes()
 if hashlib.sha256(raw).hexdigest()!=DOL_SHA256 or hashlib.sha256(attributes).hexdigest()!=ATTR_SHA:raise ValueError('Pinned source set differs')
 db=VehicleAttributes(attributes)
 if a.reuse_report:
  original=json.loads(a.reuse_report.read_text())
  if original['source_sha256']!={'dol':DOL_SHA256,'attributes':ATTR_SHA}:raise ValueError('Cached source identities differ')
  cache=original['cache'];limits=original['limits'];instructions=original['original_instructions']
 else:
  ref=SourcePerformanceReference(raw,db);cache,limits,instructions=ref.initialize()
 strings=bytearray(b'\0');offsets={};records=[]
 for entry in cache:
  key=int(entry['key'],16);row=db.find('pvehicle',key)
  field=db.field_value(row,'MODEL');literal=field['value']['text']
  if not literal:raise ValueError('Original physical model identity is absent')
  ecar=db.find('ecar',literal.lower())['key']
  allowed=db.field_value(row,'RandomOpponent')
  entry['model']=literal;entry['model_key']='%08x'%ecar;entry['model_field']=field;entry['random_opponent_field']=allowed
  if literal not in offsets:offsets[literal]=len(strings);strings.extend(literal.encode('ascii')+b'\0')
  records.append(struct.pack('<4I6f2I',key,ecar,offsets[literal],allowed['value'],*entry['stock'],*entry['maximum'],0,0))
 data=bytearray(128)+b''.join(records)+strings
 struct.pack_into('<4s7I',data,0,b'NRS1',1,len(data),0,len(records),128,128+len(records)*48,0)
 data[32:64]=bytes.fromhex(ATTR_SHA);data[64:96]=bytes.fromhex(DOL_SHA256);struct.pack_into('<I',data,12,zlib.crc32(data[16:]))
 a.output.mkdir(parents=True,exist_ok=True);target=a.output/'opponent-performance.nrs'
 if target.exists() and target.read_bytes()!=data:raise ValueError('Existing source cache differs')
 target.write_bytes(data)
 report={'schema':1,'source_sha256':{'dol':DOL_SHA256,'attributes':ATTR_SHA},'cache':cache,'limits':limits,'original_instructions':instructions,'rows':len(cache),'random_opponent_rows':sum(bool(e['random_opponent_field']['value']) for e in cache),'native_bytes':len(data),'native_sha256':hashlib.sha256(data).hexdigest(),
 'source_functions':['Physics::Info::Init80225DF4','PerfLevel::Analyze80225C80','PerfStats::Fetch8022525C','PerfLevel::Rate80225B04','PerformanceMaps::FindLimits80225CD8','Attrib::Class::AddCollection80050F38/GetFirstCollection800509B0/GetNextCollection800509DC'],
 'boundaries':['Actual attribute lookup and instance construction are supplied from pinned VLT layouts, with source RefSpec fields and original collection-export insertion order',
 'Maximum-package endpoint selects original component array end only for positive source upgrades; GetPercent returns actual endpoint0or1; intermediate upgrades/junkman not implemented by this export',
 'FastMem allocation/free and bMemSet are modeled fixture services; original arithmetic and instruction bytes remain unchanged',
 'Gekko paired-single numerical model excludes FPSCR/subnormal/rare binary64 FMA ties; no hardware performance claims']}
 (a.output/'manifest.json').write_text(json.dumps(report,indent=2)+'\n')
 print(json.dumps({k:report[k] for k in ['rows','random_opponent_rows','original_instructions','native_bytes','native_sha256']}))

if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__)
 for n in ['dol','attributes','output']:p.add_argument('--'+n,type=Path,required=True)
 p.add_argument('--reuse-report',type=Path,help='Repack an existing source-identity checked original execution report')
 build(p.parse_args())
