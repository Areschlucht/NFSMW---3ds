#!/usr/bin/env python3
"""Capture actual initial CarsInGame sun-relative source light directions.

Original scalar and paired-single mathematical instructions execute offline;
no reference implementation or instructions are included in the 3DS runtime.
This is original input recovery, not a complete car material shader.
"""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import zlib
from build_original_car_lights import capture
from map_recovery_contact_reference import OriginalContactReference
from vehicle_dolphin_frsqrte import DolphinFrsqrteReference
from vehicle_ppc_reference import DOL_SHA256


def build(dol,sun_packet,dolphin,destination):
    from unicorn import UC_HOOK_CODE
    from unicorn import ppc_const as r
    code=dol.read_bytes();_,rigs=capture(dol)
    car=next(x for x in rigs if x['name']=='CarsInGame');rig=bytes.fromhex(car['original_be'])
    sun=sun_packet.read_bytes()
    if sun[:4]!=b'NSU1' or sun[32:64].hex()!=DOL_SHA256 or struct.unpack_from('<I',sun,12)[0]!=zlib.crc32(sun[16:]):
        raise ValueError('Unrecognized original sun packet')
    count,stride=struct.unpack_from('<2I',sun,16)
    if count!=5 or stride!=64 or len(sun)!=96+count*stride:raise ValueError('Original sun layout differs')
    selected=[]
    for i in range(count):
        row=sun[96+i*64:96+(i+1)*64];name=row[8:32].split(b'\0',1)[0].decode('ascii')
        if name in ('MIDDAY','SUNSET'):selected.append((name,struct.unpack_from('<I',row)[0],struct.unpack_from('<3f',row,32)))
    if {x[0]for x in selected}!={'MIDDAY','SUNSET'}:raise ValueError('Missing actual time-of-day records')
    rows=[]
    with DolphinFrsqrteReference(dolphin) as estimate:
        ref=OriginalContactReference(code,estimate)
        ref.extra_allowed=((0x80060ac0,0x80060b8c),(0x800f99ec,0x800f9ed0),(0x8010b704,0x8010b7e8),
            (0x800f9510,0x800f960c),(0x800f9420,0x800f9510),
            (0x8005ce20,0x8005d338),(0x8005e090,0x8005e168),(0x80329fa4,0x8032a008))
        u=ref.u;stack=0x7000f000;fragment_stop=[False]
        # A previous whole call may cache a block through this later fragment
        # boundary. Stop explicitly before executing the color continuation.
        def stop_fragment(uc,address,size,data):
            if fragment_stop[0] and address==0x800f9d10:uc.emu_stop()
        u.hook_add(UC_HOOK_CODE,stop_fragment)
        def normalize(v):
            u.mem_write(0x60000100,struct.pack('>3f',*v))
            u.reg_write(r.UC_PPC_REG_1,stack);u.reg_write(r.UC_PPC_REG_LR,0x6000fff0)
            u.reg_write(r.UC_PPC_REG_3,0x60000200);u.reg_write(r.UC_PPC_REG_4,0x60000100)
            u.emu_start(0x80060ac0,0x6000fff0,count=1024,timeout=1000000)
            if u.reg_read(r.UC_PPC_REG_PC)!=0x6000fff0:raise ValueError('Original normalize budget exceeded')
            return struct.unpack('>3f',bytes(u.mem_read(0x60000200,12)))
        for name,key,position in selected:
            world_sun=normalize(position);u.mem_write(0x8041a678,struct.pack('>3f',*world_sun));u.mem_write(0x60001000,rig)
            directions=[]
            for slot in range(1,4):
                # Actual elSetupLights state entering its source mode2 arm.
                if struct.unpack_from('>I',rig,4+slot*28)[0]!=2:raise ValueError('CarsInGame source mode changed')
                u.reg_write(r.UC_PPC_REG_1,stack);u.reg_write(r.UC_PPC_REG_0,2)
                for reg,value in ((r.UC_PPC_REG_19,0x43300000),(r.UC_PPC_REG_20,0x803e0000),(r.UC_PPC_REG_23,0x60001008),(r.UC_PPC_REG_24,0x6000100c),(r.UC_PPC_REG_29,slot*28),(r.UC_PPC_REG_31,0x60000300)):
                    u.reg_write(reg,value)
                for reg,value in ((26,0),(27,0.0054931640625),(28,180),(30,struct.unpack('>d',ref.dol.read(0x803ddab0,8))[0]),(31,90)):
                    ref.putfloating(reg,value)
                fragment_stop[0]=True
                u.emu_start(0x800f9c40,0x800f9d10,count=8192,timeout=1000000)
                fragment_stop[0]=False
                if u.reg_read(r.UC_PPC_REG_PC)!=0x800f9d10:raise ValueError('Original mode2 direction budget exceeded')
                vector=struct.unpack('>3f',bytes(u.mem_read(0x60000300,12)))
                directions.append(normalize(vector))
            # Execute the entire source producer independently of the fragment
            # entry fixture, checking actual branch choice and all six vectors.
            u.mem_write(0x60002000,bytes(292));u.mem_write(0x60003000,bytes(16))
            u.mem_write(0x60003100,struct.pack('>16f',1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1))
            u.reg_write(r.UC_PPC_REG_1,stack);u.reg_write(r.UC_PPC_REG_LR,0x6000fff0)
            for reg,value in ((r.UC_PPC_REG_3,0x60002000),(r.UC_PPC_REG_4,0x60001000),(r.UC_PPC_REG_5,0x60003000),(r.UC_PPC_REG_6,0),(r.UC_PPC_REG_7,0x60003100),(r.UC_PPC_REG_8,0)):
                u.reg_write(reg,value)
            u.emu_start(0x800f99ec,0x6000fff0,count=32768,timeout=2000000)
            if u.reg_read(r.UC_PPC_REG_PC)!=0x6000fff0 or u.reg_read(r.UC_PPC_REG_3)!=1:raise ValueError('Whole source rig producer failed')
            context=bytes(u.mem_read(0x60002000,292))
            whole=[tuple(struct.unpack_from('>f',context,0x44+i*4+a*16)[0]for a in range(3))for i in range(3)]
            if whole!=directions:raise ValueError(('Whole/fragment original direction mismatch',name,whole,directions))
            colours=struct.unpack_from('>12f',context,4)
            rows.append(dict(name=name,key=f'{key:08x}',source_position=position,world_sun_direction=world_sun,directions_source=directions,colour_rows=colours))
    payload=b''
    for row in rows:
        payload+=struct.pack('<II24s24f',int(row['key'],16),0,row['name'].encode(),*row['world_sun_direction'],*[x for v in row['directions_source']for x in v],*row['colour_rows'])
    native=bytearray(struct.pack('<4s7I',b'NLD1',1,96+len(payload),0,len(rows),128,0,0)+bytes.fromhex(DOL_SHA256)+hashlib.sha256(sun).digest()+payload)
    struct.pack_into('<I',native,12,zlib.crc32(native[16:]))
    destination.mkdir(parents=True,exist_ok=True);(destination/'car-light-directions.nld').write_bytes(native)
    report=dict(schema=1,dol_sha256=DOL_SHA256,source_sun_packet_sha256=hashlib.sha256(sun).hexdigest(),native_sha256=hashlib.sha256(native).hexdigest(),rig_source_address='8046134c',profiles=rows,
        original_ranges=['elSetupLights source mode2 800F9C40..9D0C','CartesianToSpherical800F9510','SphericalToCartesian800F9420','bNormalize80060AC0','original bSinCos/bASin/bATan'],
        limits=['Initial CarsInGame rig only; source mode2 world directions before local context transforms',
            'No final harmonic vertex colors, reflected UVs or TEV material pass',
            'Initial authored sun only; runtime sun/rig overrides must regenerate or use their source producer'])
    (destination/'manifest.json').write_text(json.dumps(report,indent=2)+'\n');return report


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--dol',type=Path,required=True);p.add_argument('--sun-packet',type=Path,required=True);p.add_argument('--dolphin',type=Path,required=True);p.add_argument('--destination',type=Path,required=True)
    a=p.parse_args();print(json.dumps(build(a.dol,a.sun_packet,a.dolphin,a.destination),indent=2))
