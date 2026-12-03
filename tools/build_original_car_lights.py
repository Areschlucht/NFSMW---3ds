#!/usr/bin/env python3
"""Capture original GC shaper-rig constructors, not invented lighting values.

The bounded scalar initializer contains no calls. Its entry registers are the
values established by the immediately preceding original static initializer.
Only authored data is exported; active view/material consumers remain separate.
"""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import zlib
from vehicle_ppc_reference import OriginalPpcReference, DOL_SHA256

START, END = 0x80115ae0, 0x801162c8
NAMES = ('GCSpecial','Default','BackRoom','CarLot','CShop','QRace','Safehouse',
         'CarsInGame','Characters','CharactersBackup','Scenery','WorldObjects')


def capture(dol):
    from unicorn.ppc_const import UC_PPC_REG_1, UC_PPC_REG_15, UC_PPC_REG_28, UC_PPC_REG_31, UC_PPC_REG_FPR30, UC_PPC_REG_FPR31, UC_PPC_REG_MSR, UC_PPC_REG_PC
    raw = dol.read_bytes()
    if hashlib.sha256(raw).hexdigest() != DOL_SHA256:
        raise ValueError('Unrecognized original executable')
    ref = OriginalPpcReference(raw)
    ref.allowed = ((START, END),)
    ref.write_ranges = ((0x80460f8c, 0x804615f4),)
    u = ref.uc
    u.reg_write(UC_PPC_REG_1, ref.STACK)
    u.reg_write(UC_PPC_REG_15, 0x80460000)
    u.reg_write(UC_PPC_REG_31, 0x80460000)
    u.reg_write(UC_PPC_REG_28, 0)
    u.reg_write(UC_PPC_REG_FPR30, struct.unpack('>Q', struct.pack('>d', 1.0))[0])
    u.reg_write(UC_PPC_REG_FPR31, 0)
    u.reg_write(UC_PPC_REG_MSR, 0x2000)
    u.emu_start(START, END, count=4096, timeout=1000000)
    if u.reg_read(UC_PPC_REG_PC) != END:
        raise ValueError('Original shaper constructor exceeded bounds')
    rows = []
    for i, name in enumerate(NAMES):
        address = 0x80460f94+i*136
        data = bytes(u.mem_read(address, 136))
        lights = []
        for n in range(4):
            mode, theta, phi, red, green, blue, scale = struct.unpack_from('>I6f', data, 4+n*28)
            lights.append(dict(mode=mode, theta=theta, phi=phi, rgb=[red,green,blue], scale=scale))
        rows.append(dict(name=name, source_address=f'{address:08x}', original_be=data.hex(), lights=lights))
    return ref, rows


def build(dol, destination):
    ref, rows = capture(dol)
    payload = bytearray()
    for row in rows:
        raw = bytes.fromhex(row['original_be'])
        payload += struct.pack('<II32s', int(row['source_address'],16), 0, row['name'].encode())
        payload += b''.join(raw[n:n+4][::-1] for n in range(0,136,4))
    code = ref.dol.read(START, END-START)
    native = bytearray(struct.pack('<4s7I', b'NLR1',1,96+len(payload),0,len(rows),176,0,0)+
        bytes.fromhex(DOL_SHA256)+hashlib.sha256(code).digest()+payload)
    struct.pack_into('<I',native,12,zlib.crc32(native[16:]))
    destination.mkdir(parents=True,exist_ok=True)
    (destination/'car-light-rigs.nlr').write_bytes(native)
    report = dict(schema=1,dol_sha256=DOL_SHA256,original_scalar_range=[f'{START:08x}',f'{END:08x}'],
        original_code_sha256=hashlib.sha256(code).hexdigest(),native_sha256=hashlib.sha256(native).hexdigest(),
        rows=rows,selection='CarRenderInfo802CC568..600: flow6 selects CarsInGame; FE garage types select their source rigs',
        limits=['Constructor values only; later edits/weather/override inputs remain separate',
            '8010A788 is eEnvMap::UpdateCameras, not car light producer',
            'Static gx_Lighting three-light branch requires actual blending-matrix predicate; ordinary car shading is not proved by that branch'])
    (destination/'manifest.json').write_text(json.dumps(report,indent=2)+'\n')
    return report


if __name__ == '__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--dol',type=Path,required=True);p.add_argument('--destination',type=Path,required=True)
    a=p.parse_args();r=build(a.dol,a.destination);print(json.dumps({'profiles':len(r['rows']),'native_sha256':r['native_sha256']}))
