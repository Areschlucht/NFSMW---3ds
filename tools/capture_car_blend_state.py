#!/usr/bin/env python3
"""Observe original texture blend/alpha/depth selector at its API boundaries."""
import argparse
import json
from pathlib import Path
import struct
from vehicle_ppc_reference import OriginalPpcReference,DOL_SHA256

def capture(dol,output):
 from unicorn import UC_HOOK_CODE
 from unicorn import ppc_const as r
 ref=OriginalPpcReference(dol.read_bytes());u=ref.uc;calls=[]
 boundaries={0x801064fc:('depth_state',2),0x80106564:('z_compare_location',1),0x8010895c:('fog_selector',2),0x8034043c:('GXSetBlendMode',4),0x8033fe70:('GXSetAlphaCompare',5)}
 def hook(uc,address,size,unused):
  if address not in boundaries:return
  name,count=boundaries[address];calls.append(dict(name=name,args=[uc.reg_read(r.UC_PPC_REG_3+i)for i in range(count)]))
  uc.reg_write(r.UC_PPC_REG_PC,uc.reg_read(r.UC_PPC_REG_LR))
 u.hook_add(UC_HOOK_CODE,hook)
 ref.allowed=((0x80106630,0x80106870),*[(a,a+4)for a in boundaries])
 ref.write_ranges=((0x8041afb0,0x8041afc0),)
 records=[]
 for mode in range(10):
  for alpha in(0,1,2):
   calls.clear();texture=bytearray(0x80);texture[0x55]=alpha;texture[0x56]=mode
   u.mem_write(ref.INSTANCE,bytes(texture));u.mem_write(0x8041afb0,b'\0\xff\x28\0'+struct.pack('>3I',0xffffffff,0xffffffff,0xffffffff))
   ref._call(0x801066d8,ref.INSTANCE,r4=0)
   blend=next(c['args']for c in calls if c['name']=='GXSetBlendMode')
   expected=[1,4,1,5]if mode==2 else[1,4,5,5]if 1<=mode<=8 else[0,4,5,5]if mode==0 else[0,1,0,5]
   assert blend==expected
   depth=next(c['args']for c in calls if c['name']=='depth_state');assert depth==[1,int(mode==0 or mode>8)]
   # Reset cached alpha state to255 ensures source issues compare every case.
   compare=next(c['args']for c in calls if c['name']=='GXSetAlphaCompare');assert compare==([4,40,0,7,0]if alpha==1 else[7,0,0,7,0])
   records.append(dict(blend_mode=mode,alpha_test_mode=alpha,calls=list(calls)))
 report=dict(dol_sha256=DOL_SHA256,original='eSetBlendMode801066D8',cases=len(records),records=records,limits=['Original selector executed, helper/GX boundaries observed; fog helper not evaluated','Material-bound texture and actual harmonic finalalpha must still be provided'])
 output.parent.mkdir(parents=True,exist_ok=True);output.write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({'cases':len(records),'matched':True}))
if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--dol',type=Path,required=True);p.add_argument('--output',type=Path,required=True);a=p.parse_args();capture(a.dol,a.output)
