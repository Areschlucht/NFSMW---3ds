#!/usr/bin/env python3
"""Export original Blacklist biography and rival-challenge SMS text privately.
Original language bytes remain in the packet. Numeric IDs and strings are
resolved from pinned gameplay/English/DOL sources, never a written synopsis.
"""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import zlib
from career_progression_source import GAMEPLAY_SHA,DOL_SHA,run_lua
from race_display_text import ENGLISH_SHA256,language_entries
from vehicle_dol import DolImage
from vehicle_attributes import vlt_hash

def key(text):
 v=0xffffffff
 for c in text.encode('ascii'):
  if 97<=c<=122:c-=32
  v=(v*33+c)&0xffffffff
 return v

def export(gameplay,english,dol,catalog,scripts):
 if tuple(hashlib.sha256(x).hexdigest() for x in (gameplay,english,dol))!=(GAMEPLAY_SHA,ENGLISH_SHA256,DOL_SHA):raise ValueError('Original source identity differs')
 im=DolImage(dol);lang=language_entries(english)
 addresses=(0x803e0984,0x803e0798,0x803e09a0,0x803e09bc,0x803e09d8,0x803df978,0x803df94c,0x803df93c)
 formats=[im.c_string(a) for a in addresses]
 rows=[];pool=bytearray();evidence=[];cases=0
 script=next(s for s in scripts if s['name']=='stategraph_race_bin_rival_unlocked_handler_stateenter')
 from frontend_flow_inventory import frontend_jdlz
 from build_opening_career import Lua50
 encoded=gameplay[script['compressed_offset']:script['compressed_offset']+script['compressed_bytes']]
 if hashlib.sha256(encoded).hexdigest()!=script['compressed_sha256']:raise ValueError('Original Lua envelope differs')
 if encoded[:4]==b'JDLZ':decoded,trailer=frontend_jdlz(encoded)
 else:
  from nfs_huff_reference import decode
  decoded=decode(encoded,script['decoded_bytes']);trailer=b''
 if hashlib.sha256(decoded).hexdigest()!=script['decoded_sha256'] or Lua50(decoded).root!=script['prototype']:raise ValueError('Original Lua prototype differs')
 prototype=script['prototype']['children'][0]
 for b in catalog['bin_definitions']:
  f=b['fields'];index=f[f'0x{vlt_hash("BinIndex"):08x}']['value']
  if index==16:continue
  sms=f[f'0x{vlt_hash("SMSRivalChallenge"):08x}'];value=sms['value']
  if sms['source_sha256']!=GAMEPLAY_SHA or bytes.fromhex(sms['original_bytes'])!=gameplay[sms['file_offset']:sms['file_offset']+4] or struct.unpack('>i',bytes.fromhex(sms['original_bytes']))[0]!=value or not -1<=value<=149:raise ValueError('Original SMS numeric field differs')
  texts=[];keys=[];offsets=[]
  for n,fmt in enumerate(formats):
   identity=fmt%(index if n<5 else value);k=key(identity)
   raw=lang.get(k,{}).get('raw',b'')
   if n<5 and not raw:raise ValueError('Missing original biography '+identity)
   if value>0 and n>=5 and not raw:raise ValueError('Missing challenge text '+identity)
   keys.append(k);offsets.append(len(pool));pool+=raw+b'\0';texts.append({'identity':identity,'key':f'{k:08x}','language_offset':lang.get(k,{}).get('file_offset')})
  # Execute the actual generic state-entry script, preserving SMS-before-unlock.
  for count in (0,1,2,5):
   calls=[];bosses={float(i+1):i+0x1234 for i in range(count)}
   env={'EAddSMS':lambda i:calls.append(('sms',int(i))),'Game':{'UnlockRace':lambda i:calls.append(('race',i))},'ChangeState':lambda name:calls.append(('state',name))}
   run_lua(prototype,[{'SMSRivalChallenge':float(value),'BossRaces':bosses},{},{'NumRivalRaces':float(count)}],env)
   expected=([('sms',value)] if value>0 else [])+[('race',bosses[float(i+1)]) for i in range(count)]+([('state','done')] if not count else [])
   if calls!=expected:raise ValueError('Source rival entry notification order differs')
   cases+=1
  rows.append((index,int(b['key'],16),value&0xffffffff,*keys,*offsets));evidence.append({'bin':index,'sms_source':sms,'strings':texts})
 rows.sort();payload=b''.join(struct.pack('<19I',*r) for r in rows)+pool
 raw=bytearray(128)+payload;struct.pack_into('<4s7I',raw,0,b'NCB1',1,len(raw),0,15,76,128+15*76,len(pool));raw[32:128]=bytes.fromhex(GAMEPLAY_SHA+ENGLISH_SHA256+DOL_SHA);struct.pack_into('<I',raw,12,zlib.crc32(raw[16:]))
 return bytes(raw),{'schema':1,'source_lua_cases':cases,'mismatches':0,'formats':[{'address':hex(a),'text':f} for a,f in zip(addresses,formats)],'bins':evidence,'limits':['Native challenge inbox implements these source IDs only; full150 SMS scheduling, voice timing and unrelated SMS events are separate owners.','Final bin1 custom ending is not admitted by the generic native rival ledger.']}

def main():
 p=argparse.ArgumentParser()
 for n in ('gameplay','english','dol','catalog','scripts','output'):p.add_argument('--'+n,type=Path,required=True)
 a=p.parse_args();raw,report=export(a.gameplay.read_bytes(),a.english.read_bytes(),a.dol.read_bytes(),json.loads(a.catalog.read_text()),json.loads(a.scripts.read_text()));a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_bytes(raw);report.update(bytes=len(raw),sha256=hashlib.sha256(raw).hexdigest());a.output.with_suffix('.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:report[k] for k in ('bytes','sha256','source_lua_cases','mismatches')}))
if __name__=='__main__':main()
