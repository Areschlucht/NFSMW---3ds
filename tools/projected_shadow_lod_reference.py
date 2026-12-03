#!/usr/bin/env python3
"""Original RideInfo/CarRenderInfo LOD producer and source enum evidence."""
import argparse
import itertools
import json
from pathlib import Path
import struct
from mw_debug_info import DebugInfo
from vehicle_ppc_reference import OriginalPpcReference,DOL_SHA256
def capture(dol,elf,output):
    from unicorn import ppc_const as r
    ref=OriginalPpcReference(dol.read_bytes());u=ref.uc
    ride=ref.INSTANCE+0x2000;cri=ref.INSTANCE+0x4000;bank=ref.INSTANCE+0x10000;car_type=68
    ref.allowed=((0x802da3d0,0x802da51c),(0x80278440,0x8027844c),(0x802c8070,0x802c80a8),(0x802cc7a0,0x802cc7c8))
    ref.write_ranges=((ride,ride+0x400),(cri,cri+0x1800))
    u.mem_write(0x80437980,struct.pack('>I',bank));records=[]
    for render_usage,car_type_usage,user_mode,flow in itertools.product(range(7),(0,2),(0,1,2),(3,6)):
        u.mem_write(ride,bytes(0x400));u.mem_write(bank+car_type*208+148,struct.pack('>I',car_type_usage));u.mem_write(0x80435838,struct.pack('>I',user_mode));u.mem_write(0x8047ff04,struct.pack('>I',flow))
        for reg,value in((r.UC_PPC_REG_1,ref.STACK),(r.UC_PPC_REG_MSR,0x2000),(r.UC_PPC_REG_3,ride),(r.UC_PPC_REG_4,car_type),
            (r.UC_PPC_REG_5,render_usage),(r.UC_PPC_REG_6,0),(r.UC_PPC_REG_7,0)):
            u.reg_write(reg,value)
        u.emu_start(0x802da3d0,0x802da51c,count=1024)
        ranges=struct.unpack('>4I',u.mem_read(ride+8,16))
        u.reg_write(r.UC_PPC_REG_1,ref.STACK)
        world=(1,1)if render_usage<=1 else(2,4)
        frontend=(1,1)if render_usage<=1 else(1,4)
        if car_type_usage==2:world=(2,4);frontend=(2,4)
        if user_mode==1:world=(2,2)
        if render_usage==6:world=(0,0)
        assert ranges==(*world,*frontend)
        u.reg_write(r.UC_PPC_REG_11,0x80480000);u.reg_write(r.UC_PPC_REG_22,ride);u.reg_write(r.UC_PPC_REG_31,cri)
        u.emu_start(0x802c8070,0x802c80a8,count=32)
        admitted=struct.unpack('>2I',u.mem_read(cri+0x1610,8));assert admitted==(frontend if flow==3 else world)
        selected=[]
        for distance_bucket in range(5):
            for reg,value in((r.UC_PPC_REG_6,admitted[0]),(r.UC_PPC_REG_11,admitted[1]),(r.UC_PPC_REG_7,distance_bucket),(r.UC_PPC_REG_5,distance_bucket)):
                u.reg_write(reg,value)
            u.emu_start(0x802cc7a0,0x802cc7c8,count=32)
            pair=struct.unpack('>2I',u.mem_read(ref.STACK+0x5a4,8))
            if pair!=(min(distance_bucket+admitted[0],admitted[1]),)*2:raise ValueError((render_usage,car_type_usage,user_mode,flow,distance_bucket,admitted,pair))
            selected.append(pair[0])
        records.append(dict(car_render_usage=render_usage,car_type_usage=car_type_usage,user_mode=user_mode,flow=flow,ride_ranges=ranges,car_render_range=admitted,selected_lod_by_distance_bucket=selected))
    enums={};members={}
    with DebugInfo(elf)as debug:
        for name in('eUserMode','CarRenderUsage','CARPART_LOD'):
            enums[name]=next(debug.enum_values(d)for d in debug.find(name)if debug.enum_values(d))
        for name,offsets in(('RideInfo',(8,12,16,20)),('CarRenderInfo',(0x78,0x7c,0x1610,0x1614))):
            members[name]=next([(m['name'],m['offset'])for m in debug.members(d)if m['offset']in offsets]for d in debug.find(name)if any(m['offset']in offsets for m in debug.members(d)))
    report=dict(dol_sha256=DOL_SHA256,cases=len(records),mismatches=0,records=records,enums=enums,members=members,
        debug_lod_override_initial=[struct.unpack('>i',ref.dol.read(a,4))[0]for a in(0x80437330,0x80437334)],
        limits=['Init executes through LOD field initialization, before unrelated part-array memset','Render selection fragment before optional debug overrides; actual source initialized overrides are recorded','CarTypeInfo usage and CarRenderUsage are distinct enums','No full factory part loading or original gameplay camera recording asserted'])
    output.parent.mkdir(parents=True,exist_ok=True);output.write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(dict(cases=len(records),mismatches=0,player_single_lod_B=True)))
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--dol',type=Path,required=True);p.add_argument('--elf',type=Path,required=True);p.add_argument('--output',type=Path,required=True)
    a=p.parse_args();capture(a.dol,a.elf,a.output)
