#!/usr/bin/env python3
"""Extract exact private original shadow point-cloud/angle inputs, not art to Git."""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import zlib
from vehicle_ppc_reference import OriginalPpcReference,DOL_SHA256
from source_wheel_world_reference import OriginalWheelWorldReference
def build(dol,destination):
    raw=dol.read_bytes();ref=OriginalPpcReference(raw)
    sinref=OriginalWheelWorldReference(raw,None)
    sinref.extra_allowed+=((0x8005cf50,0x8005d0a0),)
    from unicorn import ppc_const as r
    sinref._run(0x8005cf50,0x6000fff0,[(r.UC_PPC_REG_1,0x7000f000),(r.UC_PPC_REG_3,0x60001000),
        (r.UC_PPC_REG_4,0x60001004),(r.UC_PPC_REG_5,4000),(r.UC_PPC_REG_LR,0x6000fff0)])
    sincos=struct.unpack('>2f',sinref.u.mem_read(0x60001000,8))
    points=struct.unpack('>64f',ref.dol.read(0x804374f8,256))
    dims=struct.unpack('>3f',b''.join(ref.dol.read(x,4)for x in(0x8040ad98,0x8040ad9c,0x8040ada0)))
    table=struct.unpack('>257H',ref.dol.read(0x80415fe4,514))
    payload=struct.pack('<69f257H2x',*points,*dims,*sincos,*table)
    packet=bytearray(struct.pack('<4s3I32s4I',b'NKP1',1,64+len(payload),0,bytes.fromhex(DOL_SHA256),16,257,4000,0)+payload)
    struct.pack_into('<I',packet,12,zlib.crc32(packet[16:]));assert len(packet)==856
    destination.mkdir(parents=True,exist_ok=True);path=destination/'projected-shadow.nkp';path.write_bytes(packet)
    report=dict(schema=1,dol_sha256=DOL_SHA256,native_sha256=hashlib.sha256(packet).hexdigest(),native_bytes=len(packet),
        point_cloud_original='804374F8',point_cloud_sha256=hashlib.sha256(ref.dol.read(0x804374f8,256)).hexdigest(),
        point_count=16,dimensions=list(dims),clamp_angle=4000,clamp_sincos=list(sincos),atan_original='80415FE4',atan_entries=257,
        provenance='Actual authored 16-point PointCloud; not recovered car collision mesh or a replacement silhouette',
        limits=['Private original source inputs; full renderer/owner/LOD admission remains separate'])
    (destination/'profile-manifest.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2));return report
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--dol',type=Path,required=True);p.add_argument('--destination',type=Path,required=True)
    a=p.parse_args();build(a.dol,a.destination)
