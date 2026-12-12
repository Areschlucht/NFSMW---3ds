#!/usr/bin/env python3
"""Export source-only chassis SetCOG fields through an explicit RefSpec."""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import zlib
from vehicle_attributes import VehicleAttributes
from vehicle_export_contact import component_reference
from vehicle_ppc_reference import DOL_SHA256
from vehicle_verify_original import ATTR_SHA

def export(attributes,dol,profile,chassis_level,*,db=None):
    raw=attributes.read_bytes()
    if hashlib.sha256(raw).hexdigest()!=ATTR_SHA or hashlib.sha256(dol.read_bytes()).hexdigest()!=DOL_SHA256:
        raise ValueError('Unrecognized original revision')
    db=VehicleAttributes(raw) if db is None else db
    if db.raw!=raw or db.sha256!=ATTR_SHA:raise ValueError('Injected attribute view does not bind original source')
    physical=db.find('pvehicle',profile)
    row,binding=component_reference(db,physical,'chassis',chassis_level)
    fields={name:db.field_value(row,name) for name in ('FRONT_WEIGHT_BIAS','ROLL_CENTER')}
    data=bytearray(112)
    struct.pack_into('<4s5I',data,0,b'NVP1',1,len(data),0,physical['key'],row['key'])
    data[32:64]=bytes.fromhex(ATTR_SHA);data[64:96]=bytes.fromhex(DOL_SHA256)
    struct.pack_into('<2f',data,96,*[fields[n]['value'] for n in fields])
    struct.pack_into('<I',data,12,zlib.crc32(data[16:]))
    return bytes(data),dict(physical_profile=profile,chassis_binding=binding,fields=fields,attributes_sha256=ATTR_SHA,dol_sha256=DOL_SHA256,sha256=hashlib.sha256(data).hexdigest())

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for name in ('attributes','dol','output'):p.add_argument('--'+name,type=Path,required=True)
    p.add_argument('--profile',required=True);p.add_argument('--chassis-level',type=int,required=True)
    a=p.parse_args();data,report=export(a.attributes,a.dol,a.profile,a.chassis_level)
    a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_bytes(data)
    a.output.with_suffix('.json').write_text(json.dumps(report,indent=2)+'\n')
    print(a.profile,len(data),report['sha256'])
