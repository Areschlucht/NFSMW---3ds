#!/usr/bin/env python3
"""Export actual stock AI physical providers and original acceleration table.
The original AIVehicle constructor calls ComputeAccelerationTable (count10),
which supplies raw top speed; normalized FE performance is not substituted.
"""
import argparse,hashlib,json,struct,zlib
from pathlib import Path
from build_opponent_performance import SourcePerformanceReference,VehicleAttributes
from vehicle_export_contact import component_reference
from vehicle_ppc_reference import DOL_SHA256
from vehicle_verify_original import ATTR_SHA
from unicorn.ppc_const import *

def build(a):
 raw=a.dol.read_bytes();attributes=a.attributes.read_bytes();manifest=json.loads(a.performance_manifest.read_text())
 if hashlib.sha256(raw).hexdigest()!=DOL_SHA256 or hashlib.sha256(attributes).hexdigest()!=ATTR_SHA or manifest['source_sha256']!={'dol':DOL_SHA256,'attributes':ATTR_SHA}:raise ValueError('Pinned source inputs differ')
 db=VehicleAttributes(attributes);ref=SourcePerformanceReference(raw,db);ref.extra_allowed+=((0x802266c4,0x80226c40),(0x802090a4,0x80209250));records=[];evidence=[];instructions=0
 for entry in manifest['cache']:
  key=int(entry['key'],16);physical=db.find('pvehicle',key);ref.instances={};ref.maximum=False;ref.attach(0x60001000,physical);ref.u.mem_write(0x60000000,bytes(64));ref.u.reg_write(UC_PPC_REG_5,0x60000010);ref.u.reg_write(UC_PPC_REG_6,10)
  valid=ref.call(0x802266c4,0x60001000,0x60000000);instructions+=ref.instructions
  top=struct.unpack('>f',bytes(ref.u.mem_read(0x60000000,4)))[0];table=struct.unpack('>10f',bytes(ref.u.mem_read(0x60000010,40)))
  provenance={}
  def field(role,name):
   row=physical if role=='pvehicle' else component_reference(db,physical,role,0)[0]
   f=db.field_value(row,name);provenance[role+'/'+name]=f;return f['value']
  mass=field('pvehicle','MASS');grip=field('tires','STATIC_GRIP');aero=field('chassis','AERO_COEFFICIENT');gravity=field('rigidbodyspecs','GRAVITY');boost=struct.unpack('<f',struct.pack('<f',field('nos','TORQUE_BOOST')+1))[0];capacity=field('nos','NOS_CAPACITY')
  records.append(struct.pack('<II21fI',key,bool(valid),*entry['stock'],mass,*grip,aero,gravity,top,boost,capacity,*table,0))
  evidence.append({'physical_key':entry['key'],'profile':entry['name'],'actual_ai_top_speed':top,'acceleration_table':table,'source_acceleration_success':bool(valid),'source_stock_performance':entry['stock'],'fields':provenance})
 skills={};skill_evidence=[]
 if a.opponent_manifest:
  from build_opening_career import GAMEPLAY_SHA256
  if not a.gameplay:raise ValueError('Original gameplay required to verify source opponent skills')
  gameplay=a.gameplay.read_bytes()
  if hashlib.sha256(gameplay).hexdigest()!=GAMEPLAY_SHA256:raise ValueError('Pinned gameplay differs')
  opponents=json.loads(a.opponent_manifest.read_text())
  for actor in opponents['source_fields']:
   field=actor['opponent_fields'][str(0xb1ece070)];key=int(actor['actor'],16);value=field['value'];offset=field['file_offset'];original=bytes.fromhex(field['original_bytes'])
   if field['source_sha256']!=GAMEPLAY_SHA256 or gameplay[offset:offset+len(original)]!=original or original!=struct.pack('>f',value):raise ValueError('Original opponent skill provenance differs')
   if key in skills and skills[key]!=value:raise ValueError('Ambiguous source opponent skill')
   if key not in skills:skill_evidence.append({'opponent':actor['actor'],'field':field})
   skills[key]=value
 data=bytearray(128)+b''.join(records)+b''.join(struct.pack('<If',key,value) for key,value in sorted(skills.items()))
 struct.pack_into('<4s7I',data,0,b'NAP2' if a.opponent_manifest else b'NAP1',2 if a.opponent_manifest else 1,len(data),0,len(records),128,96,len(skills));data[32:64]=bytes.fromhex(ATTR_SHA);data[64:96]=bytes.fromhex(DOL_SHA256)
 if a.opponent_manifest:data[96:128]=bytes.fromhex(GAMEPLAY_SHA256)
 struct.pack_into('<I',data,12,zlib.crc32(data[16:]))
 a.output.mkdir(parents=True,exist_ok=True);target=a.output/'ai-race-potentials.nap'
 if target.exists() and target.read_bytes()!=data:raise ValueError('Existing native AI provider packet differs')
 target.write_bytes(data);report={'schema':2 if a.opponent_manifest else 1,'source_sha256':{'dol':DOL_SHA256,'attributes':ATTR_SHA},'profiles':evidence,'opponent_skills':skill_evidence,'rows':len(records),'skills':len(skills),'bytes':len(data),'sha256':hashlib.sha256(data).hexdigest(),'original_acceleration_calls':len(records),'original_acceleration_instructions':instructions,'limits':['Actual source stock component RefSpecs; upgrades/NOS tuning need actual runtime providers','Original ComputeAccelerationTable and graph numeric consumers execute unmodified with explicit attribute interfaces','Source stock frontend Performance copied only for the separate bias comparison; top speed is independently computed by the original AIVehicle constructor path']};(a.output/'manifest.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:report[k] for k in ['rows','skills','bytes','sha256','original_acceleration_instructions']}))
if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__)
 for n in ['dol','attributes','performance-manifest','output']:p.add_argument('--'+n,type=Path,required=True)
 p.add_argument('--opponent-manifest',type=Path);p.add_argument('--gameplay',type=Path)
 build(p.parse_args())
