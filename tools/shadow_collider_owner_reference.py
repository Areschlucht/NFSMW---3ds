#!/usr/bin/env python3
"""Original render-to-physical collider sharing through the WUID map.

Executes the original map lookup, Create existing-owner branch and OnLoaded
attachment prefix. The actual already-created physical collider is a typed
owner boundary; no allocator, new collider or made-up triangle cache is used.
"""
import argparse
import json
from pathlib import Path
import random
import struct
from vehicle_ppc_reference import OriginalPpcReference,DOL_SHA256

def verify(a):
    from unicorn.ppc_const import UC_PPC_REG_1,UC_PPC_REG_3,UC_PPC_REG_4,UC_PPC_REG_PC,UC_PPC_REG_MSR
    ref=OriginalPpcReference(a.dol.read_bytes());u=ref.uc
    ref.allowed=((0x802d2154,0x802d2194),(0x802ecf1c,0x802ed06c),(0x802ece74,0x802ecf1c),(0x8022d91c,0x8022d924))
    ref.write_ranges=((0x81600000,0x81610000),)
    rng=random.Random(0x802d2190);direct=cached=0
    header=0x81601000;node=0x81601100;collider=0x81602000;conn=0x81603000;cri=0x81604000;owner=0x81605000
    for i in range(256):
        world_id=rng.randrange(1,0xffffffff);count=rng.randrange(1,1000)
        u.mem_write(0x804aa778,struct.pack('>4I',0,header,0,0))
        u.mem_write(header,struct.pack('>6I',0,node,node,node,0,0))
        u.mem_write(node,struct.pack('>6I',0,header,0,0,world_id,collider))
        u.mem_write(collider,bytes(0x9c));u.mem_write(collider+0x90,struct.pack('>I',count))
        u.mem_write(owner+0x8c,struct.pack('>I',world_id))
        if ref._call(0x8022d91c,owner)!=world_id:raise ValueError('Original physics owner identity mismatch')
        # Map hit must reuse physical geometry flags/masks. Fill recognizable
        # bytes and compare all except the original retain count at+90.
        body=bytearray(rng.randbytes(0x9c));struct.pack_into('>I',body,0x90,count);u.mem_write(collider,bytes(body))
        raw=bytearray(0x70);struct.pack_into('>I',raw,0x30,world_id);u.mem_write(conn,bytes(raw));u.mem_write(cri,bytes(0x40))
        def prefix():
            u.reg_write(UC_PPC_REG_1,ref.STACK);u.reg_write(UC_PPC_REG_3,conn);u.reg_write(UC_PPC_REG_4,cri);u.reg_write(UC_PPC_REG_MSR,0x2000)
            u.emu_start(0x802d2154,0x802d2194,count=1000,timeout=1000000)
            if u.reg_read(UC_PPC_REG_PC)!=0x802d2194:raise ValueError('Original render owner binding budget exceeded')
        prefix()
        expected=bytearray(body);struct.pack_into('>I',expected,0x90,count+1)
        if bytes(u.mem_read(collider,0x9c))!=expected:raise ValueError('Original Create changed shared physical collider beyond retaining it')
        if struct.unpack('>I',u.mem_read(conn+0x5c,4))[0]!=collider or struct.unpack('>I',u.mem_read(cri+0x38,4))[0]!=collider:
            raise ValueError('Original render owner did not bind physical collider')
        direct+=1
        prefix()
        if bytes(u.mem_read(collider,0x9c))!=expected:raise ValueError('Cached source renderer duplicated collider retain')
        cached+=1
    report=dict(dol_sha256=DOL_SHA256,original_map_and_create_attachments=direct,original_cached_attachments=cached,
        mismatches=0,source_world_id_getter='PhysicsObject.GetWorldID8022D91C',
        source_paths=['DrawCar8025F5D4..F8 obtains ISimable.GetWorldID slotEC;8025F680 writes Pkt_Car_Open+8',
            'CarRenderConn802D3E20 forwards packet+8 to VehicleRenderConn.Load;802D2360 WorldRef.Set',
            'RigidBody8023323C..64 obtains same ISimable.GetWorldID slotEC and WCollider.Create',
            'VehicleRenderConn.OnLoaded802D2154..2190 binds existing WUID collider through unchanged map lookup/Create'],
        scope='Body-first same-nonzero-WUID renderer binding only. New/absent-ID allocation and lifetime release are separate.',
        physical_cache_modified=False)
    a.output.write_text(json.dumps(report,indent=2)+'\n');return report

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--dol',type=Path,required=True)
    p.add_argument('--output',type=Path,required=True);print(json.dumps(verify(p.parse_args()),indent=2))
