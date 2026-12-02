#!/usr/bin/env python3
"""Export original pvehicle part maxima/references, distinct from installed levels.

Original Attrib data stays private. This resolves the actual DOL part map and
typed inherited fields; it does not generate an interior mutable Attrib graph.
"""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import zlib
from vehicle_attributes import VehicleAttributes
from vehicle_dol import DolImage
from vehicle_ppc_reference import DOL_SHA256
from vehicle_verify_original import ATTR_SHA
from vehicle_vlt_hash import vlt_hash

PART_MAP=0x8041f080

def source_maps(image):
    result=[]
    for kind in range(7):
        at=PART_MAP+kind*28;raw=image.read(at,28);words=struct.unpack('>7I',raw)
        if words[0]!=kind or words[2]!=words[6]:raise ValueError('Unexpected original part-map identity')
        name=image.c_string(words[1])
        if vlt_hash(name)!=words[6]:raise ValueError('Original part-map name/class differs')
        result.append(dict(source_type=kind,name=name,class_key=words[6],reference_field=words[2],
            maximum_field=words[3],current_field=words[4],junkman_field=words[5],
            address=f'{at:08x}',original_bytes=raw.hex()))
    return result

def part_record(db,physical,m):
    try:reference=db.field_value(physical,m['reference_field'])
    except KeyError:return None
    maximum=db.field_value(physical,m['maximum_field'])
    if maximum['type']!='EA::Reflection::Int32' or not isinstance(maximum['value'],int):raise ValueError('Part maximum is not original Int32')
    if reference['type']!='Attrib::RefSpec':raise ValueError('Part references have wrong original type')
    refs=reference['value'];refs=refs['values'] if isinstance(refs,dict) and 'values' in refs else [refs]
    if not 1<=len(refs)<=16:raise ValueError('Unsupported original part reference count')
    for ref in refs:
        if ref['class_key']!=m['class_key']:raise ValueError('Part RefSpec class differs from source map')
        if ref['collection_key']:db.find(ref['class_key'],ref['collection_key'])
    return dict(physical_key=f'{physical["key"]:08x}',physical_name=db.label(physical['key']),**m,
        maximum_level=maximum['value'],references=refs,maximum_provenance=maximum,reference_provenance=reference)

def export(attributes,dol):
    raw=attributes.read_bytes();exe=dol.read_bytes()
    if hashlib.sha256(raw).hexdigest()!=ATTR_SHA or hashlib.sha256(exe).hexdigest()!=DOL_SHA256:raise ValueError('Unknown original revision')
    db=VehicleAttributes(raw);maps=source_maps(DolImage(exe));records=[];absent=[]
    for (cls,key),physical in sorted(db.collections.items()):
        if cls!=vlt_hash('pvehicle'):continue
        for m in maps:
            record=part_record(db,physical,m)
            if record is None:absent.append(dict(physical_key=f'{key:08x}',source_type=m['source_type']))
            else:records.append(record)
    refs=sum(len(r['references']) for r in records);data=bytearray(128+len(records)*40)
    for i,r in enumerate(records):
        at=len(data)
        for ref in r['references']:data.extend(struct.pack('<I',ref['collection_key']))
        struct.pack_into('<7Ii2I',data,128+i*40,int(r['physical_key'],16),r['source_type'],r['class_key'],r['reference_field'],
            r['maximum_field'],r['current_field'],r['junkman_field'],r['maximum_level'],len(r['references']),at)
    struct.pack_into('<4s7I',data,0,b'NUP1',1,len(data),0,len(records),128,40,refs)
    data[32:64]=bytes.fromhex(ATTR_SHA);data[64:96]=bytes.fromhex(DOL_SHA256)
    struct.pack_into('<I',data,12,zlib.crc32(data[16:]))
    starters=(0x39dae0f8,0x5a784095,0x79054b53,0x5bff2fb0,0xa6ee7a11)
    for key in starters:
        if {r['source_type'] for r in records if int(r['physical_key'],16)==key}!=set(range(7)):raise ValueError('Missing actual starter source part-map binding')
    report=dict(format='NUP1',records=len(records),references=refs,bytes=len(data),sha256=hashlib.sha256(data).hexdigest(),
        source_sha256=dict(attributes=ATTR_SHA,dol=DOL_SHA256),source_map=maps,records_provenance=records,absent_reference_fields=absent,
        limits=['Actual per-physical-car source maxima and ordered references only',
                'Installed levels are not RefSpec array indices; interior levels need complete source Attrib graph mutation',
                'No live purchase, installation, save or upgraded driving admission'])
    return bytes(data),report

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for name in ('attributes','dol','output'):p.add_argument('--'+name,type=Path,required=True)
    a=p.parse_args();data,report=export(a.attributes,a.dol);a.output.mkdir(parents=True,exist_ok=True)
    target=a.output/'upgrade-parts.nup'
    if target.exists() and target.read_bytes()!=data:raise ValueError('Existing private part-map packet differs')
    target.write_bytes(data);(a.output/'manifest.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps({k:report[k] for k in ('format','records','references','bytes','sha256')}))
