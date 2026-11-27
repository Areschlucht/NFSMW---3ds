#!/usr/bin/env python3
"""Export source-bound opening NIS special-vehicle registry; private assets."""
import argparse,hashlib,json,struct,zlib
from pathlib import Path
from opening_nis_export import chunks,bhash
from vehicle_dol import DolImage
from vehicle_attributes import VehicleAttributes
from vehicle_vlt_hash import vlt_hash
from vehicle_ppc_reference import DOL_SHA256
from vehicle_verify_original import ATTR_SHA
from map_recovery_contact_reference import OriginalContactReference
from unicorn.ppc_const import *
NAMES=('GenericStart','IntroNis04','IntroNis05','IntroNis10','IntroNisDD','EndingNis03')
ROOT_SHA='4164d8be4fd215d682b803202055abc10ffcb28a56942645e6554b3e7dac57fc'
class OriginalVehicles(OriginalContactReference):
 def __init__(self,dol):
  super().__init__(dol,None);self.extra_allowed=((0x80284564,0x80284bf4),(0x80042a38,0x80042a9c),(0x80195400,0x80195744),(0x80314d48,0x80314db4))
 def _hook(self,u,pc,size,data):
  if pc==0x6000fff0:u.emu_stop();return
  if pc==0x80314950:
   u.mem_write(u.reg_read(UC_PPC_REG_3),bytes(u.reg_read(UC_PPC_REG_5)));u.reg_write(UC_PPC_REG_PC,u.reg_read(UC_PPC_REG_LR));return
  if pc==0x8005e4ac:
   u.mem_write(u.reg_read(UC_PPC_REG_3),('cop%d'%u.reg_read(UC_PPC_REG_5)).encode()+b'\0');u.reg_write(UC_PPC_REG_PC,u.reg_read(UC_PPC_REG_LR));return
  if pc==0x8003bde0:
   at=u.reg_read(UC_PPC_REG_4);row=struct.unpack('>16I',u.mem_read(at,64));self.created.append(dict(driver_class=row[8],physical_key=row[9],driver_style=row[15]));u.reg_write(UC_PPC_REG_3,0x60004000);u.reg_write(UC_PPC_REG_PC,u.reg_read(UC_PPC_REG_LR));return
  if pc==0x8019480c:u.reg_write(UC_PPC_REG_3,0x60004200);u.reg_write(UC_PPC_REG_PC,u.reg_read(UC_PPC_REG_LR));return
  if pc in (0x6000f010,0x6000f020):
   if pc==0x6000f020:self.registered.append(struct.unpack('>I',u.mem_read(u.reg_read(UC_PPC_REG_4),4))[0])
   u.reg_write(UC_PPC_REG_PC,u.reg_read(UC_PPC_REG_LR));return
  super()._hook(u,pc,size,data)
 def prepare(self,mode):
  u=self.u;self.instructions=0;self.created=[];self.registered=[]
  u.mem_write(0x60004000,struct.pack('>I',0x60004100));u.mem_write(0x60004200,struct.pack('>II',0x60004100,0x60004300));u.mem_write(0x60004328,struct.pack('>hHI',0,0,0x6000f010));u.mem_write(0x804358c4,struct.pack('>I',0x60005000));u.mem_write(0x60005004,struct.pack('>I',0x60005100));u.mem_write(0x60005110,struct.pack('>hHI',0,0,0x6000f020));u.mem_write(0x60006000,bytes(0x100));u.mem_write(0x7000f000,bytes(4096))
  u.reg_write(UC_PPC_REG_1,0x7000ff00);u.reg_write(UC_PPC_REG_LR,0x6000fff0);u.reg_write(UC_PPC_REG_3,0x60006000);u.reg_write(UC_PPC_REG_4,mode&0xffffffff)
  u.emu_start(0x80284564,0x6000fff0,count=50000)
  if u.reg_read(UC_PPC_REG_PC)!=0x6000fff0:raise ValueError('Original vehicle preparation budget exceeded')
  return self.created,self.registered,self.instructions
def build(a):
 raw=a.root_bundle.read_bytes();dol=a.dol.read_bytes();attrs=a.attributes.read_bytes()
 digest=lambda b:hashlib.sha256(b).hexdigest()
 if digest(raw)!=ROOT_SHA or digest(dol)!=DOL_SHA256 or digest(attrs)!=ATTR_SHA:raise ValueError('Original input identities differ')
 found=[]
 for k,x,y in chunks(raw,0,len(raw)):
  if k==0x80037050:
   found.extend((p,q) for child,p,q in chunks(raw,x,y) if child==0x37070)
 if len(found)!=1:raise ValueError('Actual animation candidate chunk ambiguous')
 start,end=found[0]
 if end-start!=4180:raise ValueError('Original CAnimCandidateData size differs')
 count=struct.unpack_from('<I',raw,start+24)[0]
 if count>55:raise ValueError('Special-car list exceeds actual source storage')
 mapping={}
 for i in range(count):
  key,mode=struct.unpack_from('<Ii',raw,start+0xe9c+i*8)
  if key in mapping:raise ValueError('Duplicate scene special-car binding')
  mapping[key]=mode
 d=DolImage(dol);db=VehicleAttributes(attrs);scenes=[];records=[];strings=bytearray(b'\0');offsets={};reference=OriginalVehicles(dol);original_instructions=0
 for name in NAMES:
  key=bhash(name);mode=mapping.get(key,-1)
  if mode==-1:physical=[]
  elif mode in (0,1):physical=[0x9537acb7]+([0x5d6e3e54]*7 if mode==1 else [])
  elif 2<=mode<=10:physical=list(struct.unpack('>8I',d.read(0x804154c8+(mode-2)*32,32)))
  elif mode==11:raise ValueError('Cross preset branch needs actual preset binding; absent from six opening scenes')
  else:raise ValueError('Unsupported original special-car selector')
  created,registered,instructions=reference.prepare(mode);original_instructions+=instructions
  if [x['physical_key'] for x in created]!=physical or any(x['driver_class']!=5 or x['driver_style']!=2 for x in created) or registered!=[vlt_hash('cop'+str(i+1)) for i in range(len(physical))]:raise AssertionError(('Complete original PrepareVehicles differs',name,created,registered))
  actors=[];first=len(records)
  for slot,physical_key in enumerate(physical):
   row=db.find('pvehicle',physical_key);field=db.field_value(row,'MODEL');model=field['value']['text'];model_key=db.find('ecar',model.lower())['key']
   if model not in offsets:offsets[model]=len(strings);strings.extend(model.encode('ascii')+b'\0')
   records.append(struct.pack('<4I',physical_key,model_key,offsets[model],0))
   actors.append(dict(slot=8+slot,registry_name='cop'+str(slot+1),physical_key=f'{physical_key:08x}',physical_profile=db.label(physical_key),model_key=f'{model_key:08x}',model=model,model_field=field))
  scenes.append(dict(name=name,key=f'{key:08x}',special_mode=mode,first=first,count=len(actors),actors=actors))
 scene_bytes=b''.join(struct.pack('<IiII',int(x['key'],16),x['special_mode'],x['first'],x['count']) for x in scenes)
 actor_at=128+len(scene_bytes);string_at=actor_at+len(records)*16
 data=bytearray(128)+scene_bytes+b''.join(records)+strings
 struct.pack_into('<4s7I',data,0,b'NVB1',1,len(data),0,len(scenes),len(records),actor_at,string_at)
 data[32:64]=bytes.fromhex(ROOT_SHA);data[64:96]=bytes.fromhex(DOL_SHA256);data[96:128]=bytes.fromhex(ATTR_SHA)
 struct.pack_into('<I',data,12,zlib.crc32(data[16:]))
 a.output.mkdir(parents=True,exist_ok=True);(a.output/'opening-nis-vehicles.nvb').write_bytes(data)
 report=dict(schema=1,source_sha256=dict(root=ROOT_SHA,dol=DOL_SHA256,attributes=ATTR_SHA),scenes=scenes,bytes=len(data),sha256=digest(data),original_instructions=original_instructions,source_consumer='NISActivity.Load80284334 scenehash lookup + complete original PrepareVehicles80284564; driverclass5/style2, source table804154C8..804155E8',limitations=['Actual VEHICLE_RACERS registry remains live runtime provider; this pack contains only original extra NIS cop-slot constructors','Mode11 original COP_CROSS custom preset is absent from these six scenes and refused','Vehicle factory/COM casts/registration and platform string formatting/memset are explicit external service fixtures'])
 (a.output/'manifest.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(dict(scenes=len(scenes),special_actors=len(records),bytes=len(data),sha256=digest(data))))
if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--dol',required=True,type=Path);p.add_argument('--attributes',required=True,type=Path);p.add_argument('--root-bundle',required=True,type=Path);p.add_argument('--output',required=True,type=Path);build(p.parse_args())
