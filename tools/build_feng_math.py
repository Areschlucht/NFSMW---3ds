#!/usr/bin/env python3
"""Convert the supplied original bASin data table into a private native pack.

Only lookup data is emitted, no executable code. No table is embedded in source.
"""
import argparse
import hashlib
import json
import math
from pathlib import Path
import struct
import zlib
from map_recovery_dol import DolImage

DOL_SHA256='33c5eae699f871beac059b6932475cad5e9f610bb2b2298e046d043757b94166'


def build_feng_math(raw):
    if hashlib.sha256(raw).hexdigest()!=DOL_SHA256:
        raise ValueError('Wrong original USA GC executable')
    table=DolImage(raw).read(0x8041595c,209*8)
    output=bytearray(64+len(table))
    struct.pack_into('<4s7I',output,0,b'NMT1',1,len(output),0,209,64,8,0)
    output[32:64]=bytes.fromhex(DOL_SHA256)
    previous=0
    for i in range(209):
        angle,pad,slope=struct.unpack_from('>HHf',table,i*8)
        if pad or not previous<=angle<=16384 or not math.isfinite(slope) or (i<208 and slope<=0):
            raise ValueError('Original bASin table is invalid')
        struct.pack_into('<HHf',output,64+i*8,angle,0,slope)
        previous=angle
    struct.pack_into('<I',output,12,zlib.crc32(output[16:]))
    return bytes(output)


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('dol',type=Path);p.add_argument('output',type=Path)
    a=p.parse_args();data=build_feng_math(a.dol.read_bytes())
    a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_bytes(data)
    print(json.dumps({'source_sha256':DOL_SHA256,'source_address':'8041595c',
                      'bytes':len(data),'records':209,'sha256':hashlib.sha256(data).hexdigest()}))


if __name__=='__main__':main()
