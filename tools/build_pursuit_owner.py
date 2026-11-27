#!/usr/bin/env python3
"""Export actual pursuit level scalar/time fields and escalation RefSpec arrays."""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import zlib
from vehicle_attributes import VehicleAttributes
from vehicle_vlt_hash import vlt_hash
from build_pursuit_progress import ATTR,DOL
FIELDS=(0x7fcee250,0x9f3d8bee,0x8ce3219f,0xeda0e29c,0x90269ac5,0xa109bcce,0x3c4e7ace,0x01cec2b4,0xac6e1ec7,0x769e8d9e,0xbef78612)
def scalar(db,row,key):
    f=db.field_value(row,key);value=f['value'];expected=struct.pack('>i' if isinstance(value,int) else '>f',value)
    if bytes.fromhex(f['original_bytes'])!=expected:raise ValueError('Original numeric bytes differ')
    return value,f
def build(attributes,dol,output,report):
    raw=attributes.read_bytes();code=dol.read_bytes()
    if hashlib.sha256(raw).hexdigest()!=ATTR or hashlib.sha256(code).hexdigest()!=DOL:raise ValueError('Unexpected original inputs')
    db=VehicleAttributes(raw);rows=[];evidence=[]
    for (cls,key),row in sorted(db.collections.items()):
        if cls!=vlt_hash('pursuitlevels'):continue
        values=[];fields=[]
        for k in FIELDS:
            value,f=scalar(db,row,k);values.append(value);fields.append(f)
        rep,f=scalar(db,row,0x1e2a1051);fields.append(f)
        times=db.field_value(row,0x80deb840);array=times['value'];original=bytes.fromhex(times['original_bytes']);cap,count,size,flags=struct.unpack_from('>4H',original)
        if count!=15 or size!=4 or count!=len(array['values']) or cap<count or flags or list(struct.unpack_from('>15f',original,8))!=array['values']:raise ValueError('Unexpected actual heat time array')
        fields.append(times);record=struct.pack('<I11fI15f',key,*values,rep,*array['values'])
        if len(record)!=112:raise ValueError('Wrong level layout')
        near,near_field=scalar(db,row,0xdc6b7f2b);fields.append(near_field)
        required,required_field=scalar(db,row,0x73fea6db);trigger,trigger_field=scalar(db,row,0xc467015c);fields.extend([required_field,trigger_field])
        rows.append(record+struct.pack('<fIII',near,required,trigger,0));evidence.append({'key':f'{key:08x}','fields':fields})
    escalation=[r for (cls,key),r in db.collections.items() if cls==vlt_hash('pursuitescalation')]
    if len(escalation)!=1:raise ValueError('Explicit escalation ownership required')
    arrays=[];source_arrays=[]
    for field in (0xd4b0cc11,0x2283ecaf):
        record=db.field_value(escalation[0],field);array=record['value'];original=bytes.fromhex(record['original_bytes']);cap,count,size,flags=struct.unpack_from('>4H',original)
        if count!=10 or size!=12 or cap<count or flags or count!=len(array['values']):raise ValueError('Unexpected escalation table')
        keys=[]
        for i,ref in enumerate(array['values']):
            cls,key,pointer=struct.unpack_from('>3I',original,8+i*12)
            if cls!=vlt_hash('pursuitlevels') or key!=ref['collection_key'] or pointer!=0 or (cls,key) not in db.collections:raise ValueError('Source RefSpec mismatch')
            keys.append(key)
        arrays.append(struct.pack('<10I',*keys));source_arrays.append(record)
    header=bytearray(128);free_at=128+len(rows)*128;race_at=free_at+40
    struct.pack_into('<4s11I',header,0,b'NPO1',1,race_at+40,0,len(rows),128,10,free_at,10,race_at,escalation[0]['key'],0)
    header[48:80]=bytes.fromhex(ATTR);header[80:112]=bytes.fromhex(DOL);image=header+b''.join(rows+arrays);struct.pack_into('<I',image,12,zlib.crc32(image[16:]));output.parent.mkdir(parents=True,exist_ok=True);output.write_bytes(image)
    result={'source_attributes_sha256':ATTR,'source_dol_sha256':DOL,'schema':1,'bytes':len(image),'sha256':hashlib.sha256(image).hexdigest(),'levels':evidence,'escalation':source_arrays,'field_order':[f'{k:08x}' for k in FIELDS],
        'limits':['Actual source escalation and heat remain mandatory owner inputs; no automatic patrol/spawn/visibility or cop damage invented','SetHeat selector uses trunc(heat)-1; cop rep indexing uses trunc(heat) directly','Source profile time array index comes from actual career blacklist byte clamped14, not guessed from event names']}
    report.parent.mkdir(parents=True,exist_ok=True);report.write_text(json.dumps(result,indent=2)+'\n');return {k:result[k] for k in ('bytes','sha256')}
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for k in ('attributes','dol','output','report'):p.add_argument('--'+k,type=Path,required=True)
    a=p.parse_args();print(json.dumps(build(a.attributes,a.dol,a.output,a.report),indent=2))
