#!/usr/bin/env python3
"""Compare native standalone speedtrap admission against unchanged source Lua5.0."""
import argparse
import ctypes as C
import hashlib
import json
from pathlib import Path
import random
import struct
import subprocess
import tempfile
from build_opening_career import Lua50
from career_progression_source import run_lua,GAMEPLAY_SHA
from frontend_flow_inventory import frontend_jdlz
ROOT=Path(__file__).resolve().parents[1]
SHIM=r'''
#include "mw_pursuit_progress.h"
#include <string.h>
int check(const void *bytes,unsigned length,float speed,int player,int world,int pursuit,int active,unsigned *award){
 MwPursuitProgressPack pack;static MwPursuitProgress s;MwPursuitProgressChange change;uint64_t run;
 if(!mw_pursuit_progress_pack_open(&pack,bytes,length)||!mw_pursuit_progress_start(&s,&pack,1,1,0)||!mw_pursuit_progress_enable_bin(&s,15))return 0;
 if(!active)for(unsigned i=0;i<s.trap_count;i++)s.traps[i].flags&=(uint16_t)~2u;
 if(active&&!mw_pursuit_progress_activate_speedtrap(&s,0xa3d3f573))return 0;
 if(pursuit&&!mw_pursuit_progress_begin(&s,&run))return 0;
 *award=0;
 if(mw_pursuit_progress_trigger_speedtrap(&s,&pack,1,0xa3d3f573,speed,player,world,&change))*award=change.bounty_awarded;
 return 1;
}
'''
def verify(gameplay,scripts,pack,output,cases):
    raw=gameplay.read_bytes()
    if hashlib.sha256(raw).hexdigest()!=GAMEPLAY_SHA:raise ValueError('Unexpected gameplay')
    name='stategraph_speedtrap_group_monitor_monitor_handler_triggerenter'
    rows=[r for r in json.loads(scripts.read_text()) if r['name']==name]
    if len(rows)!=1:raise ValueError('Original trigger script missing/duplicate')
    row=rows[0];encoded=raw[row['compressed_offset']:row['compressed_offset']+row['compressed_bytes']]
    if row['source_sha256']!=GAMEPLAY_SHA or hashlib.sha256(encoded).hexdigest()!=row['compressed_sha256']:raise ValueError('Original compressed bytes differ')
    if encoded[:4]==b'JDLZ':decoded,trailer=frontend_jdlz(encoded)
    elif encoded[:4]==b'HUFF':
        from nfs_huff_reference import decode
        decoded=decode(encoded,row['decoded_bytes']);trailer=b''
    else:raise ValueError('Unexpected bytecode envelope')
    if len(decoded)!=row['decoded_bytes'] or hashlib.sha256(decoded).hexdigest()!=row['decoded_sha256'] or trailer.hex()!=row['unused_jdlz_trailer_hex'] or Lua50(decoded).root!=row['prototype']:raise ValueError('Original decoded instructions differ')
    prototype=row['prototype']['children'][0];rng=random.Random(0xa3d3f573);buffer=C.create_string_buffer(pack.read_bytes())
    with tempfile.TemporaryDirectory() as td:
        td=Path(td);(td/'shim.c').write_text(SHIM)
        subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-ffp-contract=off','-shared','-fPIC','-I'+str(ROOT/'include'),str(ROOT/'source_bmw/mw_pursuit_progress.c'),str(td/'shim.c'),'-lm','-o',str(td/'shim.so')],check=True)
        lib=C.CDLL(str(td/'shim.so'));lib.check.argtypes=[C.c_void_p,C.c_uint,C.c_float,C.c_int,C.c_int,C.c_int,C.c_int,C.POINTER(C.c_uint)];lib.check.restype=C.c_int
        for i in range(cases):
            speed=C.c_float(([0,129.99,130,130.00001525878906,130.01,300]+[rng.uniform(0,400)])[i%7]).value
            player=bool(i&1);world=bool(i&2);pursuit=bool(i&4);active=bool(i&8);awards=[];notifications=[]
            trap={'ThreshholdSpeed':130.0,'Bounty':4000};actor={'IsPlayer':lambda _:player}
            env={'Game':{'IsActiveSpeedTrap':lambda _:world and not pursuit and active,'GetSimableSpeedKmh':lambda _:speed,
                'NotifySpeedTrapTriggered':lambda *args:notifications.append(args[-1]),'AwardPlayerBounty':lambda amount:awards.append(amount)},'HUD':{'ShowMessage':lambda *args:None}}
            run_lua(prototype,[{'SpeedTrapList':{1:trap}},{'Element':actor,'Sender':trap},{'TrapCount':1}],env)
            result=C.c_uint();assert lib.check(buffer,len(buffer.raw)-1,speed,player,world,pursuit,active,C.byref(result))
            assert result.value==sum(awards),(i,speed,player,world,pursuit,active,result.value,awards)
            assert bool(result.value)==bool(notifications)
    report={'source_sha256':GAMEPLAY_SHA,'script':name,'decoded_sha256':row['decoded_sha256'],'cases':cases,'mismatches':0,
        'boundaries':['Actual source Game.IsActiveSpeedTrap ownership predicate supplied from freeworld/livepursuit/activation state','Actual player method and speed getters supplied as explicit owner fixtures','Original source bytecode unchanged; source script strictly requires speed greater than threshold']}
    output.parent.mkdir(parents=True,exist_ok=True);output.write_text(json.dumps(report,indent=2)+'\n');return report
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for key in ('gameplay','scripts','pack','output'):p.add_argument('--'+key,type=Path,required=True)
    p.add_argument('--cases',type=int,default=4096);a=p.parse_args();print(json.dumps(verify(a.gameplay,a.scripts,a.pack,a.output,a.cases),indent=2))
