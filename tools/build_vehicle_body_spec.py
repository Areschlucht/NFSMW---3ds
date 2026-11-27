#!/usr/bin/env python3
"""Export private inherited original rigidbodyspecs profiles to own NBS1 format.

No source assets are committed. Each numeric field retains its original bytes,
collection, offset and SHA in the report. No inferred coefficients are supplied.
"""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import zlib
from vehicle_attributes import VehicleAttributes
from vehicle_verify_original import ATTR_SHA

VECTORS=('COLLISION_BOX_PAD','DRAG','WORLD_MOMENT_SCALE','OBJ_MOMENT_SCALE',
 'GROUND_ELASTICITY','OBJ_ELASTICITY','DRAG_ANGULAR','WALL_ELASTICITY','GROUND_MOMENT_SCALE','CG')
ARRAYS=('OBJ_FRICTION','WALL_FRICTION','GROUND_FRICTION')
SCALARS=('GRAVITY','NATURAL_ANGULAR_DAMPING','SLEEP_VELOCITY')
KEYS=('BASE_MATERIAL','DEFAULT_COL_BOX')
FLAGS=('NO_GROUND_COLLISIONS','IMMOBILE_OBJECT_COLLISIONS','NO_WORLD_COLLISIONS','INSTANCE_COLLISIONS_3D','NO_OBJ_COLLISIONS')
def export(db,profile):
 row=db.find('pvehicle',profile);ref=db.field_value(row,'rigidbodyspecs');v=ref['value'];spec=db.collections[(v['class_key'],v['collection_key'])]
 fields={n:db.field_value(spec,n) for n in VECTORS+ARRAYS+SCALARS+KEYS+FLAGS}
 values=[]
 for n in VECTORS:
  x=fields[n]['value']
  if len(x)!=4:raise ValueError('Expected source vec4: '+n)
  values.extend(x)
 for n in ARRAYS:
  x=fields[n]['value']['values']
  if len(x)!=2:raise ValueError('Expected exact source friction pair: '+n)
  values.extend(x)
 values.extend(fields[n]['value'] for n in SCALARS)
 data=bytearray(128)+struct.pack('<49f7I',*values,*[fields[n]['value']['hash32'] for n in KEYS],*[int(fields[n]['value']) for n in FLAGS])
 if len(data)!=352:raise ValueError('Unexpected size')
 struct.pack_into('<4s7I',data,0,b'NBS1',1,len(data),0,row['key'],spec['key'],128,49)
 data[32:64]=bytes.fromhex(ATTR_SHA);struct.pack_into('<I',data,12,zlib.crc32(data[16:]))
 return bytes(data),{'physical_profile':profile,'physical_key':f'{row["key"]:08x}','spec_key':f'{spec["key"]:08x}',
 'rigidbodyspecs':ref,'fields':fields,'bytes':len(data),'sha256':hashlib.sha256(data).hexdigest()}
def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--attributes',type=Path,required=True)
 p.add_argument('--roster-manifest',type=Path,required=True);p.add_argument('--output',type=Path,required=True);a=p.parse_args()
 raw=a.attributes.read_bytes()
 if hashlib.sha256(raw).hexdigest()!=ATTR_SHA:raise ValueError('Unknown original revision')
 db=VehicleAttributes(raw);roster=json.loads(a.roster_manifest.read_text());a.output.mkdir(parents=True,exist_ok=True)
 report={'schema':1,'attributes_sha256':ATTR_SHA,'profiles':{}}
 for name in roster['profiles']:
  data,entry=export(db,name);path=a.output/(name+'.nbs')
  if path.exists() and path.read_bytes()!=data:raise ValueError('Existing source spec differs: '+name)
  path.write_bytes(data);entry['file']=path.name;report['profiles'][name]=entry
 (a.output/'manifest.json').write_text(json.dumps(report,indent=2)+'\n');print(f'Exported {len(report["profiles"])} original body specs')
if __name__=='__main__':main()
