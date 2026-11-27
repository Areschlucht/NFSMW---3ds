#!/usr/bin/env python3
"""Export actual source collisionreactions, retaining complete record bytes.
Private source data only; source selector/getters belong to the AI/vehicle owner.
"""
import argparse,hashlib,json,struct,zlib
from pathlib import Path
from vehicle_attributes import VehicleAttributes
from vehicle_verify_original import ATTR_SHA
from vehicle_vlt_hash import vlt_hash
FIELDS=('REARSIDE_REACTION','FRONTSIDE_REACTION','FRONT_REACTION','REAR_REACTION')
def main():
 ap=argparse.ArgumentParser();ap.add_argument('--attributes',type=Path,required=True);ap.add_argument('--output',type=Path,required=True);a=ap.parse_args();raw=a.attributes.read_bytes()
 if hashlib.sha256(raw).hexdigest()!=ATTR_SHA:raise ValueError('Unknown source revision')
 db=VehicleAttributes(raw);class_key=vlt_hash('collisionreactions');a.output.mkdir(parents=True,exist_ok=True);report=dict(schema=1,attributes_sha256=ATTR_SHA,class_key=f'{class_key:08x}',profiles={})
 for row in sorted((r for r in db.collections.values()if r['class_key']==class_key),key=lambda r:r['key']):
  fields={n:db.field_value(row,n)for n in FIELDS};data=bytearray(128)
  for n in FIELDS:
   value=bytes.fromhex(fields[n]['original_bytes'])
   if fields[n]['type']!='CollisionReactionRecord'or len(value)!=24:raise ValueError('Original record layout changed')
   data.extend(struct.pack('<6I',*struct.unpack('>6I',value)))
  struct.pack_into('<4s7I',data,0,b'NRX1',1,len(data),0,row['key'],class_key,128,24);data[32:64]=bytes.fromhex(ATTR_SHA);struct.pack_into('<I',data,12,zlib.crc32(data[16:]));path=a.output/f'{row["key"]:08x}.nrx';path.write_bytes(data);report['profiles'][f'{row["key"]:08x}']=dict(file=path.name,bytes=len(data),sha256=hashlib.sha256(data).hexdigest(),fields=fields)
 bindings={};ai_class=vlt_hash('aivehicle')
 for row in sorted((r for r in db.collections.values()if r['class_key']==ai_class),key=lambda r:r['key']):
  try:goals=db.field_value(row,0x489212da)
  except KeyError:goals=None
  try:default=db.field_value(row,0x75a2bcd7)
  except KeyError:default=None
  records=[]
  if goals:
   for entry in goals['value']['values']:
    goal,cls,key,pointer=struct.unpack('>4I',bytes.fromhex(entry['raw_hex']))
    if cls!=class_key or pointer!=0 or f'{key:08x}'not in report['profiles']:raise ValueError('Unknown actual goal reaction reference')
    records.append((goal,key))
  if len(records)>8:raise ValueError('Source binding exceeds native checked budget')
  key=0
  if default:
   ref=default['value']
   if ref['class_key']!=class_key or f"{ref['collection_key']:08x}"not in report['profiles']:raise ValueError('Unknown fallback reaction')
   key=ref['collection_key']
  data=bytearray(128)+b''.join(struct.pack('<2I',*entry)for entry in records)
  struct.pack_into('<4s7I',data,0,b'NRB1',1,len(data),0,row['key'],ai_class,128,len(records));data[32:64]=bytes.fromhex(ATTR_SHA);struct.pack_into('<4I',data,64,key,int(default is not None),class_key,8);struct.pack_into('<I',data,12,zlib.crc32(data[16:]));path=a.output/f'{row["key"]:08x}.nrb';path.write_bytes(data)
  bindings[f'{row["key"]:08x}']=dict(file=path.name,default_key=f'{key:08x}',goal_references=[dict(goal=f'{goal:08x}',reaction=f'{reaction:08x}')for goal,reaction in records],source_goal_array=goals,source_default=default,sha256=hashlib.sha256(data).hexdigest())
 report['bindings']=bindings
 (a.output/'manifest.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(dict(profiles=len(report['profiles']),class_key=report['class_key'])))
if __name__=='__main__':main()
