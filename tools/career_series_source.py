#!/usr/bin/env python3
"""Export original PostRaceActivity links; compare native done transition with
original Lua context flags/commands. Private source packets stay outside Git.
"""
import argparse
import ctypes as C
import hashlib
import itertools
import json
from pathlib import Path
import struct
import subprocess
import tempfile
import zlib
from career_progression_source import GAMEPLAY_SHA,ATTR_SHA,DOL_SHA,run_lua
from vehicle_attributes import vlt_hash
ROOT=Path(__file__).resolve().parents[1]
NAME='stategraph_basicrace_done_handler_stateenter'
def script(scripts,gameplay):
 from frontend_flow_inventory import frontend_jdlz
 from build_opening_career import Lua50
 row=next(r for r in scripts if r['name']==NAME)
 raw=gameplay[row['compressed_offset']:row['compressed_offset']+row['compressed_bytes']]
 if hashlib.sha256(raw).hexdigest()!=row['compressed_sha256']:raise ValueError('Original done script envelope differs')
 if raw[:4]==b'JDLZ':decoded,trailer=frontend_jdlz(raw)
 else:
  from nfs_huff_reference import decode
  decoded=decode(raw,row['decoded_bytes']);trailer=b''
 if hashlib.sha256(decoded).hexdigest()!=row['decoded_sha256'] or Lua50(decoded).root!=row['prototype']:raise ValueError('Original done script prototype differs')
 return row['prototype']['children'][0],row

def export(catalog,gameplay):
 rows=[];evidence=[]
 for r in catalog['race_definition_candidates']:
  field=r['fields'].get(f'0x{vlt_hash("PostRaceActivity"):08x}')
  if field is None:continue
  if field['type']!='GCollectionKey' or field['source_sha256']!=GAMEPLAY_SHA:raise ValueError('Unsupported original field provenance')
  raw=bytes.fromhex(field['original_bytes']);at=field['file_offset']
  if len(raw)!=4 or gameplay[at:at+4]!=raw:raise ValueError('Original PostRaceActivity bytes differ')
  target=struct.unpack('>I',raw)[0]
  if target!=int(field['value']['raw_hex'],16):raise ValueError('Decoded target differs')
  event=int(r['key'],16);rows.append((event,target));evidence.append({'event':r['key'],'name':r['name'],'target':f'{target:08x}','source':field})
 rows.sort()
 if len(rows)!=len(set(k for k,v in rows)):raise ValueError('Duplicate source race')
 payload=b''.join(struct.pack('<2I',*r) for r in rows);raw=bytearray(128)+payload
 struct.pack_into('<4s7I',raw,0,b'NCH1',1,len(raw),0,len(rows),8,0,0);raw[32:128]=bytes.fromhex(GAMEPLAY_SHA+ATTR_SHA+DOL_SHA);struct.pack_into('<I',raw,12,zlib.crc32(raw[16:]));return bytes(raw),rows,evidence
class Pack(C.Structure):_fields_=[('data',C.c_void_p),('bytes',C.c_size_t),('crc',C.c_uint32),('count',C.c_uint32)]
class Command(C.Structure):_fields_=[('action',C.c_int),('argument',C.c_uint32)]
class Transition(C.Structure):_fields_=[('commands',Command*4),('count',C.c_uint),('running',C.c_bool),('written',C.c_bool)]
def verify(raw,rows,prototype):
 with tempfile.TemporaryDirectory() as directory:
  path=Path(directory)/'series.so';subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-shared','-fPIC','-I'+str(ROOT/'include'),str(ROOT/'source_bmw/mw_career_series.c'),'-o',str(path)],check=True);native=C.CDLL(str(path));native.mw_career_series_open.argtypes=[C.POINTER(Pack),C.c_void_p,C.c_size_t];native.mw_career_series_open.restype=C.c_bool;native.mw_career_series_done.argtypes=[C.POINTER(Pack),C.c_uint32,C.c_bool,C.c_bool,C.c_bool,C.POINTER(Transition)];native.mw_career_series_done.restype=C.c_bool
  buf=C.create_string_buffer(raw);pack=Pack();assert native.mw_career_series_open(C.byref(pack),buf,len(raw));count=0
  for (event,target),(career,abandoned,running) in itertools.product(rows,itertools.product((False,True),repeat=3)):
   calls=[];definition={'PostRaceActivity':target or None};context={'CareerRace':career,'Abandoned':abandoned,'RunningPostRace':running}
   def finalize(d):
    if d is not definition:raise ValueError('Wrong original finalization definition')
    calls.append((1,event))
   env={'Game':{'DoSpecialFinalization':finalize},'RaceStatus':{'DisableBarriers':lambda *a:calls.append((2,0)),'EnableBinBarriers':lambda *a:calls.append((3,0)),'SetRoaming':lambda *a:calls.append((4,0))},'Debug':{'Print':lambda *a:None},'Activity':{'Run':lambda key:calls.append((5,key))}}
   run_lua(prototype,[definition,{},context],env);result=Transition()
   if not native.mw_career_series_done(C.byref(pack),event,career,abandoned,running,C.byref(result)) or calls!=[(result.commands[i].action,result.commands[i].argument) for i in range(result.count)] or context['RunningPostRace']!=result.running or result.written==abandoned:raise ValueError(('Original/native race done differs',hex(event),career,abandoned,running,calls))
   count+=1
  for at,value in ((16,0xffffffff),(20,9),(24,1),(128,0),(136,struct.unpack_from('<I',raw,128)[0])):
   bad=bytearray(raw);struct.pack_into('<I',bad,at,value);struct.pack_into('<I',bad,12,zlib.crc32(bad[16:]));b=C.create_string_buffer(bytes(bad))
   if native.mw_career_series_open(C.byref(Pack()),b,len(bad)):raise ValueError('Malformed source series packet accepted')
 return count

def main():
 p=argparse.ArgumentParser()
 for n in ('catalog','gameplay','scripts','output'):p.add_argument('--'+n,type=Path,required=True)
 a=p.parse_args();gameplay=a.gameplay.read_bytes()
 if hashlib.sha256(gameplay).hexdigest()!=GAMEPLAY_SHA:raise ValueError('Unexpected USA gameplay')
 raw,rows,evidence=export(json.loads(a.catalog.read_text()),gameplay);prototype,source=script(json.loads(a.scripts.read_text()),gameplay);cases=verify(raw,rows,prototype);a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_bytes(raw);report={'schema':1,'bytes':len(raw),'sha256':hashlib.sha256(raw).hexdigest(),'records':len(rows),'linked':sum(bool(t) for _,t in rows),'original_lua_cases':cases,'mismatches':0,'script':{k:source[k] for k in ('key','name','compressed_offset','compressed_sha256','decoded_sha256')},'events':evidence};a.output.with_suffix('.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:report[k] for k in ('bytes','sha256','records','linked','original_lua_cases','mismatches')}))
if __name__=='__main__':main()
