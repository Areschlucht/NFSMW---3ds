#!/usr/bin/env python3
"""Export exact supplied visuallook rows; this is not a finished RGB filter."""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import zlib
from material_recovery_render import recover
from vehicle_dol import DolImage
from vehicle_ppc_reference import DOL_SHA256

ATTR_SHA='5b69c44ffcfc7013a3f24900b33617002b1f68f2484a9108daa5bfe5d72ad20c'

def build(attributes,dol,output):
    raw=attributes.read_bytes();code=dol.read_bytes()
    if hashlib.sha256(raw).hexdigest()!=ATTR_SHA or hashlib.sha256(code).hexdigest()!=DOL_SHA256:
        raise ValueError('Original USA input identity differs')
    proof=recover(raw,DolImage(code));records=[]
    for row in proof['rows']:
        fields=row['fields'];name=row['collection'].encode('ascii')
        if len(name)>23:raise ValueError('Source name too long')
        key=fields['ColourBloomTint']['source_collection']
        curves=[struct.unpack('>16f',bytes.fromhex(fields[n]['original_bytes']))for n in ('BlackBloomCurve','ColourBloomCurve','DetailMapCurve')]
        tint=struct.unpack('>4f',bytes.fromhex(fields['ColourBloomTint']['original_bytes']))
        scalars=[struct.unpack('>f',bytes.fromhex(fields[n]['original_bytes']))[0]for n in ('BlackBloomIntensity','ColourBloomIntensity','Desaturation','DetailMapIntensity')]
        records.append(struct.pack('<II24s56f16x',key,1,name,*[v for c in curves for v in c],*tint,*scalars))
    payload=b''.join(records)
    header=struct.pack('<4s7I',b'NVL1',1,96+len(payload),0,len(records),272,0,0)+bytes.fromhex(ATTR_SHA)+bytes.fromhex(DOL_SHA256)
    packet=bytearray(header+payload);struct.pack_into('<I',packet,12,zlib.crc32(packet[16:]))
    output.mkdir(parents=True,exist_ok=True);target=output/'visual-looks.nvl';target.write_bytes(packet)
    report=dict(schema=1,attributes_sha256=ATTR_SHA,dol_sha256=DOL_SHA256,
        packet_sha256=hashlib.sha256(packet).hexdigest(),profiles=[r['collection']for r in proof['rows']],
        source_fields=proof['rows'],scope='Authored matrices/scalars only; live state blends and GX framebuffer compositor are separate')
    (output/'manifest.json').write_text(json.dumps(report,indent=2)+'\n');return report

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--attributes',type=Path,required=True);p.add_argument('--dol',type=Path,required=True);p.add_argument('--output',type=Path,required=True)
    a=p.parse_args();r=build(a.attributes,a.dol,a.output);print(json.dumps({k:v for k,v in r.items()if k!='source_fields'},indent=2))
