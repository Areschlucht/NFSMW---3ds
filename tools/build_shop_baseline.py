#!/usr/bin/env python3
"""Export original ordered race-bin baseline award keys; keep packet private."""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import zlib
from career_progression_source import load_rows
from build_pursuit_progress import GAMEPLAY,ATTR,DOL
from vehicle_vlt_hash import vlt_hash

def build(a):
    gameplay=a.gameplay.read_bytes();attributes=a.attributes.read_bytes();dol=a.dol.read_bytes()
    if [hashlib.sha256(x).hexdigest() for x in (gameplay,attributes,dol)]!=[GAMEPLAY,ATTR,DOL]:
        raise ValueError('Unexpected original source')
    rows=load_rows(gameplay,attributes,dol);bins=[];keys=[];evidence=[]
    for bin in range(1,17):
        name=f'race_bin_{bin:02d}';r=rows[vlt_hash(name)]
        if r['name']!=name:raise ValueError('Original bin identity differs')
        f=r['fields'].get('0xbaf89280');values=[]
        if f:
            at=f['file_offset'];raw=bytes.fromhex(f['original_bytes']);v=f['value']
            if f['type']!='GCollectionKey' or f['source_sha256']!=GAMEPLAY or gameplay[at:at+len(raw)]!=raw:
                raise ValueError('Original baseline provenance differs')
            capacity,count,stride,reserved=struct.unpack_from('>4H',raw)
            if stride!=4 or reserved or count>capacity or count!=v['count'] or count>64 or len(raw)!=8+capacity*4:
                raise ValueError('Unsupported original baseline array')
            values=list(struct.unpack_from('>'+str(count)+'I',raw,8))
            if [f'{k:08x}' for k in values]!=[x['raw_hex'] for x in v['values']]:raise ValueError('Original baseline keys differ')
        bins.append((bin,len(keys),len(values)));keys.extend(values)
        evidence.append(dict(bin=bin,collection_key=f'{r["key"]:08x}',name=name,field=f,ordered_keys=[f'{k:08x}' for k in values]))
    data=bytearray(128)
    for bin,start,count in bins:data.extend(struct.pack('<3I',bin,320+start*4,count))
    for k in keys:data.extend(struct.pack('<I',k))
    struct.pack_into('<4s7I',data,0,b'NSB1',1,len(data),0,16,128,12,len(keys))
    data[32:64]=bytes.fromhex(DOL);data[64:96]=bytes.fromhex(GAMEPLAY);data[96:128]=bytes.fromhex(ATTR)
    struct.pack_into('<I',data,12,zlib.crc32(data[16:]))
    a.output.mkdir(parents=True,exist_ok=True);target=a.output/'shop-baseline.nsb'
    if target.exists() and target.read_bytes()!=data:raise ValueError('Existing private packet differs')
    target.write_bytes(data)
    report=dict(format='NSB1',bins=16,keys=len(keys),bytes=len(data),sha256=hashlib.sha256(data).hexdigest(),
                source_sha256=dict(dol=DOL,gameplay=GAMEPLAY,attributes=ATTR),provenance=evidence,
                limits=['Ordered baseline keys only; EAwardUpgrade part/car dispatch, live bin admission, purchase/install and persistence remain separate'])
    (a.output/'manifest.json').write_text(json.dumps(report,indent=2)+'\n');return report
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for n in ('gameplay','attributes','dol','output'):p.add_argument('--'+n,type=Path,required=True)
    a=p.parse_args();r=build(a);print(json.dumps({k:r[k] for k in ('format','bins','keys','bytes','sha256')}))
