#!/usr/bin/env python3
"""Capture the original ordinary-car six-stage GX material setup.

GX calls are observed boundaries, not replayed GPU output. The material cache
is a prior source-executed coefficient capture supplied as a private input.
"""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import subprocess
from vehicle_ppc_reference import OriginalPpcReference,DOL_SHA256


def capture(dol,elf,caches,output):
    from unicorn import UC_HOOK_CODE
    from unicorn import ppc_const as r
    data=json.loads(caches.read_text())
    if data['dol_sha256']!=DOL_SHA256 or data['routine']!='80109bb8':raise ValueError('Material capture source differs')
    symbols={int(v[0],16):v[2]for line in subprocess.check_output(['nm','-n',str(elf)],text=True).splitlines()if len(v:=line.split())==3 and len(v[0])==8}
    ref=OriginalPpcReference(dol.read_bytes());u=ref.uc
    if data['code_sha256']!=hashlib.sha256(ref.dol.read(0x80109c04,0x760)).hexdigest():
        raise ValueError('Material coefficient capture code identity differs')
    targets={0x803400dc:1,0x8033ca38:1,0x8033fc8c:2,0x8033fcf0:2,0x8033fd4c:2,0x8033c7b8:6,0x8033ff40:4,0x8033fbbc:6,0x8033fb34:5,0x8033fc24:6,0x8033fb78:5}
    records=[]
    def boundary(uc,address,size,unused):
        if address not in targets:return
        args=[uc.reg_read(r.UC_PPC_REG_3+i)for i in range(targets[address])]
        row=dict(address=f'{address:08x}',name=symbols[address],arguments=args)
        if address==0x8033fc8c:row['colour_rgba']=list(uc.mem_read(args[1],4))
        records.append(row);uc.reg_write(r.UC_PPC_REG_PC,uc.reg_read(r.UC_PPC_REG_LR))
    u.hook_add(UC_HOOK_CODE,boundary)
    ref.allowed=((0x8010d030,0x8010da5c),*[(v,v+4)for v in targets])
    ref.write_ranges=((ref.INSTANCE,ref.INSTANCE+0x200),(0x8041b40c,0x8041b410))
    results=[]
    for row in data['records']:
        cache=bytes.fromhex(row['cache_be_hex'])
        if len(cache)!=88:raise ValueError('Material cache layout differs')
        for material_enabled in (0,1):
            records.clear();u.mem_write(ref.INSTANCE,struct.pack('>I',ref.INSTANCE+0x100));u.mem_write(ref.INSTANCE+0x100,cache)
            u.reg_write(r.UC_PPC_REG_5,material_enabled)
            ref._call(0x8010d030,2,r4=ref.INSTANCE)
            stage_count=[x['arguments'][0]for x in records if x['address']=='803400dc']
            if stage_count!=[6]:raise ValueError('Original harmonic stage count differs')
            constants=[x['colour_rgba']for x in records if x['address']=='8033fc8c']
            expected=[list(cache[0x48:0x4c]),list(cache[0x4c:0x50])]if material_enabled else [[0]*4,[0]*4]
            if constants!=expected:raise ValueError('Original conditional material constants differ')
            results.append(dict(material=row['name'],key=row['key'],material_enabled=material_enabled,calls=list(records)))
    report=dict(dol_sha256=DOL_SHA256,cache_capture_sha256=hashlib.sha256(caches.read_bytes()).hexdigest(),
        shader='EPSHADER_CARLIGHT_HARMONICS=2',original='ps_Model8010D42C..D6F8',cases=len(results),records=results,
        material_constant_assertions=312,
        supersedes='Earlier capture passed the intended material pointer as generic helper rpm, leaving material branch disabled; graph was captured, enabled K0/K1 were not. This capture sets r4/r5 explicitly and asserts both branches against source cache bytes.',
        limits=['GX API boundary trace only, no final GPU pixel proof','Original material-enabled flag still requires actual geometry/caller binding','Two raster colors, projected texture1 coordinates and material-cache constants are required'])
    output.write_text(json.dumps(report,indent=2)+'\n');return report


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--dol',type=Path,required=True);p.add_argument('--elf',type=Path,required=True);p.add_argument('--caches',type=Path,required=True);p.add_argument('--output',type=Path,required=True)
    a=p.parse_args();report=capture(a.dol,a.elf,a.caches,a.output);print(json.dumps({'cases':report['cases']}))
