#!/usr/bin/env python3
"""Export original lap knockout parameters and opponent references as NKP1."""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import zlib
from event_type_reference import original_table
from vehicle_ppc_reference import DOL_SHA256

GAMEPLAY_SHA='7ac98113d931cd90c68dbdb8e6ba94c643eef85a9af076a5f2e71ac4072d9ab6'
def build(catalog,dol):
    if hashlib.sha256(dol).hexdigest()!=DOL_SHA256:raise ValueError('Unexpected original executable')
    provenance=catalog['summary']['source_sha256']
    if provenance['gameplay']!=GAMEPLAY_SHA or provenance['dol']!=DOL_SHA256:raise ValueError('Unexpected source catalog')
    types=dict(original_table(dol));rows=[];evidence=[];unavailable=[]
    for event in sorted(catalog['race_definition_candidates'],key=lambda x:int(x['key'],16)):
        fields=event['fields']
        if types.get(fields.get('0x0f6bcde1',{}).get('value'))!=3:continue
        knockout=fields.get('0x181462da');opponents=fields.get('0x5839fa1a');lap=fields.get('NumLaps')
        if not knockout or not opponents or not lap:
            unavailable.append({'event':event['key'],'reason':'Missing original source parameter'});continue
        k=knockout['value'];laps=lap['value'];array=opponents['value'];n=array.get('count')
        if n is None:
            unavailable.append({'event':event['key'],'reason':'No original opponent array'});continue
        if knockout['type']!='EA::Reflection::Int32' or lap['type']!='EA::Reflection::Int32' or opponents['type']!='GCollectionKey':raise ValueError('Source parameter type differs')
        if not isinstance(k,int) or not isinstance(laps,int) or not 0<k<=n<16 or not 0<laps<=0x7fffffff:raise ValueError('Unsupported original knockout tuning')
        for field,value in ((knockout,k),(lap,laps)):
            if struct.pack('>i',value).hex()!=field['original_bytes']:raise ValueError('Original scalar bytes differ')
        keys=[int(x['raw_hex'],16) for x in array['values']]
        raw=bytes.fromhex(opponents['original_bytes']);capacity,count,size,flags=struct.unpack_from('>4H',raw)
        if count!=n or len(keys)!=n or size!=4 or capacity<n or len(raw)!=8+capacity*4 or keys!=list(struct.unpack_from('>'+str(n)+'I',raw,8)) or any(not x for x in keys):raise ValueError('Original opponent array differs')
        rows.append(struct.pack('<20I',int(event['key'],16),laps,k,n,*keys,*([0]*(15-n)),0))
        evidence.append({'event':event['key'],'name':event['name'],'laps':laps,'knockouts_per_lap':k,'opponent_keys':[f'{x:08x}' for x in keys],
            'knockouts_source':{key:knockout[key] for key in ('source_collection','file_offset','source_sha256')},
            'opponents_source':{key:opponents[key] for key in ('source_collection','file_offset','source_sha256')}})
    if not rows:raise ValueError('No original knockout events')
    payload=b''.join(rows);header=bytearray(128)
    struct.pack_into('<4s5I',header,0,b'NKP1',1,128+len(payload),0,len(rows),128)
    header[64:96]=bytes.fromhex(GAMEPLAY_SHA);header[96:128]=bytes.fromhex(DOL_SHA256)
    result=header+payload;struct.pack_into('<I',result,12,zlib.crc32(result[16:]))
    return bytes(result),{'schema':1,'bytes':len(result),'sha256':hashlib.sha256(result).hexdigest(),'events':evidence,'unavailable':unavailable,
        'limits':['Source parameters do not unlock races or admit missing actors','Source array order retained; actor/gameplay owner resolution remains external']}
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--catalog',type=Path,required=True);p.add_argument('--dol',type=Path,required=True);p.add_argument('--output',type=Path,required=True);p.add_argument('--report',type=Path,required=True)
    a=p.parse_args();data,report=build(json.loads(a.catalog.read_text()),a.dol.read_bytes())
    if a.output.exists() and a.output.read_bytes()!=data:raise ValueError('Existing pack differs')
    a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_bytes(data)
    a.report.parent.mkdir(parents=True,exist_ok=True);a.report.write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps({'bytes':len(data),'events':len(report['events']),'sha256':report['sha256']}))
