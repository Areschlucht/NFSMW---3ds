#!/usr/bin/env python3
"""Export source-classified baseline part awards; keep game data private."""
import argparse
import hashlib
import json
from pathlib import Path
import struct
from types import SimpleNamespace
import zlib
from build_shop_baseline import build as build_baseline
from career_progression_source import load_rows,scalar
from build_pursuit_progress import GAMEPLAY,ATTR,DOL

def build(a):
    # Rebuild the original arrays, rather than trusting a saved list of keys.
    baseline=build_baseline(SimpleNamespace(**{**vars(a),'output':a.output/'baseline-evidence'}))
    gameplay=a.gameplay.read_bytes();attributes=a.attributes.read_bytes();dol=a.dol.read_bytes()
    rows=load_rows(gameplay,attributes,dol)
    keys=sorted({int(k,16) for b in baseline['provenance'] for k in b['ordered_keys'] if int(k,16)})
    data=bytearray(128+len(keys)*16);evidence=[]
    for i,key in enumerate(keys):
        row=rows[key];fields=row['fields']
        # A nonnull source award-category pointer enters the part branch of
        # EAwardUpgrade. These baseline records resolve to these two categories;
        # never coerce an unknown/car collection into a part award.
        kind=fields['0x0e0113fe'];name=fields['0x3c2fdaab'];level=fields['0xd267facc']
        if kind['type']!='EA::Reflection::Text' or kind['value'] not in ('physics','visual'):
            raise ValueError('Baseline award is not an admitted original part record')
        if name['type']!='EA::Reflection::Text' or not name['value'] or len(name['value'])>31 or not all(33<=ord(c)<=126 for c in name['value']):
            raise ValueError('Unsupported original upgrade type')
        for field in (kind,name,level):
            if field['source_sha256']!=GAMEPLAY:raise ValueError('Unexpected award source')
            raw=bytes.fromhex(field['original_bytes']);at=field['file_offset']
            if gameplay[at:at+len(raw)]!=raw:raise ValueError('Original award bytes differ')
        value=scalar(fields,0xd267facc)
        if level['type']!='EA::Reflection::Int32' or not isinstance(value,int):raise ValueError('Invalid original award level')
        at=len(data);data.extend(name['value'].encode('ascii')+b'\0')
        struct.pack_into('<IIiI',data,128+i*16,key,at,value,0)
        evidence.append(dict(key=f'{key:08x}',name=row['name'],category=kind['value'],type=name['value'],level=value,
                             fields=[kind,name,level]))
    struct.pack_into('<4s7I',data,0,b'NSA1',1,len(data),0,len(keys),128,16,128+len(keys)*16)
    data[32:64]=bytes.fromhex(DOL);data[64:96]=bytes.fromhex(GAMEPLAY);data[96:128]=bytes.fromhex(ATTR)
    struct.pack_into('<I',data,12,zlib.crc32(data[16:]))
    target=a.output/'shop-awards.nsa'
    if target.exists() and target.read_bytes()!=data:raise ValueError('Existing private award packet differs')
    target.write_bytes(data)
    report=dict(format='NSA1',count=len(keys),bytes=len(data),sha256=hashlib.sha256(data).hexdigest(),
                source_sha256=dict(dol=DOL,gameplay=GAMEPLAY,attributes=ATTR),provenance=evidence,
                limits=['Original baseline part awards only; live career admission, NPS persistence, purchase/install and general car awards remain separate'])
    (a.output/'manifest.json').write_text(json.dumps(report,indent=2)+'\n');return report
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for n in ('gameplay','attributes','dol','output'):p.add_argument('--'+n,type=Path,required=True)
    a=p.parse_args();r=build(a);print(json.dumps({k:r[k] for k in ('format','count','bytes','sha256')}))
