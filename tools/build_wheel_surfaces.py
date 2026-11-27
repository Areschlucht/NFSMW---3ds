#!/usr/bin/env python3
"""Export source SimSurface identities and scalar layout fields, without tuning."""
import argparse,hashlib,json,math,struct
from pathlib import Path
from vehicle_attributes import VehicleAttributes
from vehicle_vlt_hash import vlt_hash
from vehicle_verify_original import ATTR_SHA
FIELDS=('LATERAL_GRIP','DRIVE_GRIP','ROLLING_RESISTANCE','STICK')
def build(path):
 raw=path.read_bytes()
 if hashlib.sha256(raw).hexdigest()!=ATTR_SHA:raise ValueError('Unknown original attributes revision')
 db=VehicleAttributes(raw);rows=[]
 for (kind,key),row in db.collections.items():
  if kind!=vlt_hash('simsurface'):continue
  fields={n:db.field_value(row,n) for n in FIELDS}
  values=[fields[n]['value'] for n in FIELDS]
  if not all(isinstance(v,(int,float)) and math.isfinite(v) and v>=0 for v in values):raise ValueError('Invalid source surface field')
  rows.append(dict(key=key,name=db.label(key),values=values,fields=fields))
 rows.sort(key=lambda r:r['key']);unknown=vlt_hash('unknown')
 if unknown not in {r['key'] for r in rows}:raise ValueError('Source unknown collection missing')
 data=struct.pack('<4s3I',b'NWS1',1,len(rows),unknown)+b''.join(struct.pack('<I4f',r['key'],*r['values']) for r in rows)
 return data,dict(schema=1,attributes_sha256=ATTR_SHA,unknown_key=f'{unknown:08x}',surfaces=rows,sha256=hashlib.sha256(data).hexdigest(),limits=['Original keys replace relocated Attrib pointers','Source collection lookup/layout supplied offline; runtime query never substitutes an unknown key with asphalt'])
if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('attributes',type=Path);p.add_argument('output',type=Path);a=p.parse_args();data,report=build(a.attributes);a.output.write_bytes(data);a.output.with_suffix('.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='surfaces'}))
