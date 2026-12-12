#!/usr/bin/env python3
"""Capture actual GX API calls emitted by the original GC contrast shader.

GX calls are explicit trace boundaries, not reimplemented arithmetic. Their
arguments are captured before returning to the unchanged caller. This is GPU
state evidence, not proof of framebuffer sampling/composite output.
"""
import argparse
import json
from pathlib import Path
import struct
import subprocess
from vehicle_ppc_reference import OriginalPpcReference,DOL_SHA256

def capture(a):
    from unicorn import UC_HOOK_CODE
    from unicorn.ppc_const import UC_PPC_REG_1,UC_PPC_REG_3,UC_PPC_REG_LR,UC_PPC_REG_PC
    symbols={int(v[0],16):v[2]for line in subprocess.check_output(['nm','-n',str(a.elf)],text=True).splitlines()if len(v:=line.split())==3 and len(v[0])==8}
    ref=OriginalPpcReference(a.dol.read_bytes());u=ref.uc
    targets={0x803400dc:1,0x8033ca38:1,0x8033f99c:1,0x8033fc8c:2,0x8033fcf0:2,0x8033fd4c:2,
        0x8033c7b8:6,0x8033ff40:4,0x8033f5f4:3,0x8033f8b0:3,0x8033f76c:3,0x8033f588:10,
        0x8033fbbc:6,0x8033fb34:5,0x8033fc24:6,0x8033fb78:5}
    records=[]
    def boundary(uc,address,size,unused):
        if address not in targets:return
        argc=targets[address];args=[uc.reg_read(UC_PPC_REG_3+i)for i in range(min(argc,8))]
        if argc>8:args.extend(struct.unpack('>2I',bytes(uc.mem_read(uc.reg_read(UC_PPC_REG_1)+8,8))))
        row=dict(address=f'{address:08x}',name=symbols[address],arguments=args)
        if address==0x8033fc8c:row['colour_rgba']=list(uc.mem_read(args[1],4))
        if address==0x8033f5f4:row['matrix_2x3']=list(struct.unpack('>6f',bytes(uc.mem_read(args[1],24))))
        records.append(row);uc.reg_write(UC_PPC_REG_PC,uc.reg_read(UC_PPC_REG_LR))
    u.hook_add(UC_HOOK_CODE,boundary)
    u.mem_write(0x8041b40c,bytes(4))
    ref.allowed=((0x8010c804,0x8010cc5c),*[(v,v+4)for v in targets]);ref.write_ranges=((0x8041b40c,0x8041b410),)
    ref._call(0x8010c804,0)
    report=dict(dol_sha256=DOL_SHA256,source='psMWScreenContrast8010C804',calls=records,
        scope='Original caller executed; GX API boundaries captured. Texture bindings, swap state, EFB copies and final GPU pixels are separate.')
    a.output.write_text(json.dumps(report,indent=2)+'\n');return report

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--dol',type=Path,required=True);p.add_argument('--elf',type=Path,required=True);p.add_argument('--output',type=Path,required=True)
    r=capture(p.parse_args());print(json.dumps({'calls':len(r['calls']),'dol_sha256':r['dol_sha256']}))
