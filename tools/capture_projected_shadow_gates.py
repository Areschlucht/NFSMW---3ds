#!/usr/bin/env python3
"""Execute original projected-shadow caller and entry gates, without rendering."""
import argparse
import itertools
import json
from pathlib import Path
import struct
from vehicle_ppc_reference import OriginalPpcReference,DOL_SHA256
def capture(dol,output):
    from unicorn import UC_HOOK_CODE
    from unicorn import ppc_const as r
    ref=OriginalPpcReference(dol.read_bytes());u=ref.uc;events=[]
    def hook(uc,pc,size,unused):
        if pc in(0x802cfdbc,0x802cf720):
            events.append(pc);uc.reg_write(r.UC_PPC_REG_PC,uc.reg_read(r.UC_PPC_REG_LR))
    u.hook_add(UC_HOOK_CODE,hook)
    ref.allowed=((0x802cc294,0x802cc2bc),(0x802cc6b4,0x802cc6b8),
        (0x802cca50,0x802cca60),(0x802ccb4c,0x802ccbcc),(0x802cfdbc,0x802cfdc0),(0x802cf720,0x802cf724))
    ref.write_ranges=()
    cri=ref.INSTANCE;info=cri+0x2000;ride=cri+0x3000;view=cri+0x4000
    u.mem_write(cri,bytes(0x1800));u.mem_write(info,bytes(0xd0));u.mem_write(ride,bytes(0x100));u.mem_write(view,bytes(0x100))
    u.mem_write(cri+0x78,struct.pack('>2I',ride,info));u.reg_write(r.UC_PPC_REG_1,ref.STACK);u.reg_write(r.UC_PPC_REG_MSR,0x2000)
    for reg,value in((r.UC_PPC_REG_26,cri),(r.UC_PPC_REG_22,view),(r.UC_PPC_REG_27,cri+0x5000),(r.UC_PPC_REG_28,cri+0x5100),(r.UC_PPC_REG_31,cri+0x5200)):u.reg_write(reg,value)
    records=[]
    for flow,car_type,usage,argument,enabled in itertools.product((3,5,6),(4,41,68),(0,1,2),(0,1),(0,1)):
        u.mem_write(0x8047ff04,struct.pack('>I',flow));u.mem_write(0x80437304,struct.pack('>I',enabled))
        u.mem_write(ride,struct.pack('>I',car_type));u.mem_write(info+0x94,struct.pack('>I',usage))
        u.mem_write(ref.STACK+0x714,struct.pack('>I',argument));u.mem_write(ref.STACK+0x5a4,struct.pack('>I',1))
        u.emu_start(0x802cc294,0x802cc2bc,count=32);u.emu_start(0x802cc6b4,0x802cc6b8,count=4)
        u.emu_start(0x802cca50,0x802cca60,count=8);events.clear();u.emu_start(0x802ccb4c,0x802ccbcc,count=128)
        expected=bool(enabled and argument==0 and flow!=3 and car_type!=4 and usage!=2)
        actual=0x802cf720 in events;assert actual==expected
        assert (0x802cfdbc in events)==bool(enabled and argument==0)
        records.append(dict(flow=flow,car_type=car_type,usage=usage,draw_argument=argument,enabled=enabled,projected_called=actual,ambient_called=0x802cfdbc in events))
    # Execute the actual signed LOD compare and conditional branch. Stop at
    # either its accepted body or its rejected epilogue before numeric work.
    ref.allowed=((0x802cf750,0x802cf75c),(0x802cfda0,0x802cfda4))
    entered=[]
    def entry_hook(uc,pc,size,unused):
        if pc in(0x802cf758,0x802cfda0):entered.append(pc);uc.reg_write(r.UC_PPC_REG_PC,ref.STOP)
    u.hook_add(UC_HOOK_CODE,entry_hook)
    lods=[]
    for lod in range(5):
        entered.clear();u.reg_write(r.UC_PPC_REG_27,lod);u.emu_start(0x802cf750,ref.STOP,count=8)
        assert entered==([0x802cf758]if lod<=2 else[0x802cfda0]);lods.append(dict(lod=lod,admitted=lod<=2))
    result=dict(dol_sha256=DOL_SHA256,caller_cases=len(records),caller_records=records,lod_records=lods,mismatches=0,
        limits=['Actual caller/entry gates, not outer visibility or numeric/render success','Further dshad/hull/opacity gates remain in producer','Existing native starter metadata has usage0 and nonheli IDs; real selected source LOD still requires owner binding'])
    output.parent.mkdir(parents=True,exist_ok=True);output.write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(dict(caller_cases=len(records),lod_cases=len(lods),mismatches=0)))
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--dol',type=Path,required=True);p.add_argument('--output',type=Path,required=True)
    a=p.parse_args();capture(a.dol,a.output)
