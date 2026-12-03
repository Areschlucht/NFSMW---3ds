#!/usr/bin/env python3
"""Package source-executed GC car material caches for private native admission."""
import argparse
import hashlib
import json
import math
from pathlib import Path
import struct
import zlib
from vehicle_dol import DolImage
from vehicle_ppc_reference import DOL_SHA256


def build(dol,caches,destination):
    raw=dol.read_bytes();data=json.loads(caches.read_text());image=DolImage(raw)
    if hashlib.sha256(raw).hexdigest()!=DOL_SHA256 or data['dol_sha256']!=DOL_SHA256 or data['routine']!='80109bb8' or data['code_sha256']!=hashlib.sha256(image.read(0x80109c04,0x760)).hexdigest():
        raise ValueError('Original material-cache provenance differs')
    records=[];keys=set();names=set()
    for row in data['records']:
        key=int(row['key'],16);name=row['name'];cache=bytes.fromhex(row['cache_be_hex'])
        if not key or key in keys or name in names or not 0<len(name)<32 or not all(c in 'ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_' for c in name) or len(cache)!=88 or not all(math.isfinite(f)for f in struct.unpack_from('>18f',cache)):
            raise ValueError('Invalid source material-cache row')
        keys.add(key);names.add(name)
        records.append(struct.pack('<I32s',key,name.encode())+b''.join(cache[i:i+4][::-1]for i in range(0,88,4))+bytes(4))
    if len(records)!=156:raise ValueError('Original global material coverage differs')
    native=bytearray(struct.pack('<4s7I',b'NHM1',1,96+128*len(records),0,len(records),128,0,0)+bytes.fromhex(DOL_SHA256)+hashlib.sha256(caches.read_bytes()).digest()+b''.join(records))
    struct.pack_into('<I',native,12,zlib.crc32(native[16:]));destination.mkdir(parents=True,exist_ok=True)
    (destination/'car-harmonic-materials.nhm').write_bytes(native)
    report=dict(schema=1,dol_sha256=DOL_SHA256,cache_capture_sha256=hashlib.sha256(caches.read_bytes()).hexdigest(),native_sha256=hashlib.sha256(native).hexdigest(),records=len(records),bytes=len(native),
        limits=['Original coefficient capture used executable static defaults; later customized/runtime material updates need their producer',
            'Source material selection must resolve original strip key and actual CARSKIN paint override; no missing-key fallback'])
    (destination/'manifest.json').write_text(json.dumps(report,indent=2)+'\n');return report


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--dol',type=Path,required=True);p.add_argument('--caches',type=Path,required=True);p.add_argument('--destination',type=Path,required=True)
    a=p.parse_args();print(json.dumps(build(a.dol,a.caches,a.destination),indent=2))
