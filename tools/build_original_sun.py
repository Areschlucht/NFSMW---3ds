#!/usr/bin/env python3
"""Extract authored USA GC SunInfo records; never synthesize light parameters."""
import argparse
import hashlib
import json
import math
from pathlib import Path
import struct
import zlib
from vehicle_dol import DolImage
from vehicle_ppc_reference import DOL_SHA256

PART_SHA='b3f1d54abd0f1d41693c1af280a8b44a00f3a8599c6b68bb20808a6322591857'
PART_OFFSET=0x587588
ARCHIVE_OFFSET=264241152+PART_OFFSET

def build(part,dol,destination):
    raw=part.read_bytes();code=dol.read_bytes()
    if hashlib.sha256(raw).hexdigest()!=PART_SHA or hashlib.sha256(code).hexdigest()!=DOL_SHA256:
        raise ValueError('Unrecognized original part/executable')
    im=DolImage(code)
    if im.c_string(0x803ddd44)!='MIDDAY' or im.c_string(0x803ddd4c)!='SUNSET':
        raise ValueError('Original time-of-day selection strings differ')
    kind,size=struct.unpack_from('<2I',raw,PART_OFFSET)
    if (kind,size)!=(0x34202,5*272):raise ValueError('Unexpected original SunInfo chunk')
    source=raw[PART_OFFSET:PART_OFFSET+8+size];records=[];packed=[]
    for i in range(5):
        record=source[8+i*272:8+(i+1)*272]
        version,key=struct.unpack_from('<2I',record)
        name=record[8:32].split(b'\0',1)[0].decode('ascii')
        expected=0xffffffff
        for ch in name.encode('ascii'):expected=(expected*33+ch)&0xffffffff
        values=struct.unpack_from('<6f',record,32)
        if version!=2 or key!=expected or not all(math.isfinite(x)for x in values):
            raise ValueError('Original SunInfo record differs')
        packed.append(struct.pack('<2I24s6f2I',key,version,name.encode('ascii'),*values,0,0))
        records.append(dict(name=name,key=f'{key:08x}',source_record_offset=ARCHIVE_OFFSET+8+i*272,
            position_source=list(values[:3]),shadow_position_source=list(values[3:])))
    payload=b''.join(packed)
    data=bytearray(struct.pack('<4s7I',b'NSU1',1,96+len(payload),0,len(records),64,0,0)+
        bytes.fromhex(DOL_SHA256)+hashlib.sha256(source).digest()+payload)
    struct.pack_into('<I',data,12,zlib.crc32(data[16:]))
    destination.mkdir(parents=True,exist_ok=True)
    (destination/'sun.nsu').write_bytes(data)
    result=dict(schema=1,dol_sha256=DOL_SHA256,part_sha256=PART_SHA,archive='ZZDATA1.BIN',
        source_chunk_offset=ARCHIVE_OFFSET,source_chunk_sha256=hashlib.sha256(source).hexdigest(),
        native_sha256=hashlib.sha256(data).hexdigest(),profiles=records,
        selection='SetCurrentSunInfo800FDA3C hashes MIDDAY or SUNSET selected by GetCurrentTimeOfDay8030B15C',
        coordinates='source render XYZ; viewer=(sourceX,sourceZ,-sourceY)',
        boundaries=['SunInfo is not the final car ambient/diffuse three-light rig',
            'No shadow mesh, terrain projector, weather modulation or automatic time-of-day cycle is implemented'])
    (destination/'manifest.json').write_text(json.dumps(result,indent=2)+'\n')
    return result

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--part',type=Path,required=True);p.add_argument('--dol',type=Path,required=True)
    p.add_argument('--destination',type=Path,required=True);a=p.parse_args()
    print(json.dumps(build(a.part,a.dol,a.destination),indent=2))
