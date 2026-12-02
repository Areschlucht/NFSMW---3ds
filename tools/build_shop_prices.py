#!/usr/bin/env python3
"""Export original frontend carparts FECarPartInfo prices, privately.

GetUnlockableInfo8017B850 consumes original entity3B874697 and row1002EA65.
This packet does not resolve mutable unlock state or install physical upgrades.
"""
import argparse
import hashlib
import json
import math
import struct
import zlib
from pathlib import Path
from vehicle_attributes import VehicleAttributes
from vehicle_ppc_reference import DOL_SHA256
from vehicle_vlt_hash import vlt_hash
from camera_recovery_verify import ATTR_SHA

FRONTEND_SHA='adbb364d58f348ee95d2b59e99d0312b1bd8079d77be7bc76bd40461ee2cc9c2'
def build(a):
    attrs=a.attributes.read_bytes();frontend=a.frontend.read_bytes();dol=a.dol.read_bytes()
    for data,wanted in ((attrs,ATTR_SHA),(frontend,FRONTEND_SHA),(dol,DOL_SHA256)):
        if hashlib.sha256(data).hexdigest()!=wanted:raise ValueError('Unexpected original source')
    base=VehicleAttributes(attrs);db=VehicleAttributes(frontend,dependency=base)
    records={};provenance=[]
    for row in db.collections.values():
        if row['class_key']!=vlt_hash('frontend'):continue
        # LookupFEPartInfo compares Instance.GetParent directly, not the
        # ancestor chain. Child subclasses are not silently included.
        if row['parent']!=vlt_hash('carparts'):continue
        fields=db.fields(row);entity_field=fields['0x3b874697'];price_field=fields['0x1002ea65']
        if entity_field['type']!='eUnlockableEntity' or price_field['type']!='FECarPartInfo':raise ValueError('Unexpected source type')
        entity=struct.unpack('>I',bytes.fromhex(entity_field['original_bytes']))[0]
        if not 0<entity<=56:raise ValueError('Invalid source entity')
        entries=[]
        for item in price_field['value']['values']:
            raw=bytes.fromhex(item['raw_hex']);level,unknown,price=struct.unpack('>IIf',raw)
            if level>7 or not math.isfinite(price) or not 0<=price<2147483648:raise ValueError('Unsupported source row')
            key=entity,level
            if key in records:raise ValueError('Ambiguous source entity/level')
            records[key]=struct.pack('<IIIf',entity,level,unknown,price)
            entries.append(dict(level=level,source_word_4=unknown,source_cost=price,cost=int(price)))
        for f in (entity_field,price_field):
            at=f['file_offset'];raw=bytes.fromhex(f['original_bytes'])
            if f['source_sha256']!=FRONTEND_SHA or frontend[at:at+len(raw)]!=raw:raise ValueError('Provenance mismatch')
        provenance.append(dict(collection_key=f'{row["key"]:08x}',name=fields['CollectionName']['value'],entity=entity,
                               entity_field=entity_field,price_field=price_field,records=entries))
    if not records or len(records)>512:raise ValueError('Invalid source count')
    data=bytearray(128)+b''.join(records[k]for k in sorted(records))
    struct.pack_into('<4s7I',data,0,b'NSP1',1,len(data),0,len(records),128,16,0)
    data[32:64]=bytes.fromhex(DOL_SHA256);data[64:96]=bytes.fromhex(FRONTEND_SHA);data[96:128]=bytes.fromhex(ATTR_SHA)
    struct.pack_into('<I',data,12,zlib.crc32(data[16:]))
    a.output.mkdir(parents=True,exist_ok=True);target=a.output/'shop-prices.nsp'
    if target.exists()and target.read_bytes()!=data:raise ValueError('Existing private packet differs')
    target.write_bytes(data)
    report=dict(format='NSP1',categories=len(provenance),records=len(records),bytes=len(data),
                sha256=hashlib.sha256(data).hexdigest(),source_sha256=dict(dol=DOL_SHA256,frontend=FRONTEND_SHA,attributes=ATTR_SHA),
                provenance=provenance,limits=['Prices only; original availability/current unlock levels, vehicle part applicability, install/purchase policy and physical upgrades are separate'])
    (a.output/'manifest.json').write_text(json.dumps(report,indent=2)+'\n')
    return report
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for n in ('attributes','frontend','dol','output'):p.add_argument('--'+n,type=Path,required=True)
    a=p.parse_args();r=build(a);print(json.dumps({k:r[k]for k in ('format','categories','records','bytes','sha256')}))
