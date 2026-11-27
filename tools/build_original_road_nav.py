#!/usr/bin/env python3
"""Export unchanged original WRoadNetwork arrays for the source navigation owner."""
import argparse,hashlib,json,struct,zlib
from pathlib import Path
from street_systems_export import network

def build(source):
    raw=source.read_bytes();_,_,entries=network(raw);out=bytearray(64);counts=[];offsets=[]
    for tag in ('RNnd','RNsg','RNpf','RNrd'):
        entry=entries[tag];out.extend(bytes((-len(out))%16));offsets.append(len(out));counts.append(entry['count']);out.extend(raw[entry['data_offset']:entry['data_offset']+entry['bytes']])
    out.extend(bytes((-len(out))%16));invalid=len(out);out.extend(bytes(64));out[:4]=b'NRN1';struct.pack_into('<15I',out,4,1,len(out),zlib.crc32(out[64:])&0xffffffff,*counts,*offsets,invalid,0,0,0)
    return bytes(out),{'source_sha256':hashlib.sha256(raw).hexdigest(),'network_sha256':hashlib.sha256(out).hexdigest(),'bytes':len(out),'nodes':counts[0],'segments':counts[1],'profiles':counts[2],'roads':counts[3],'raw_arrays':entries,'limits':['Original runtime race-route flag updates remain owner work; no static road flags changed','Does not include initial-current-road projection, occlusion or complete NPC activation']}
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--l2ra',type=Path,required=True);p.add_argument('--output',type=Path,required=True);p.add_argument('--report',type=Path,required=True);a=p.parse_args();data,report=build(a.l2ra);a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_bytes(data);a.report.parent.mkdir(parents=True,exist_ok=True);a.report.write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='raw_arrays'},indent=2))
