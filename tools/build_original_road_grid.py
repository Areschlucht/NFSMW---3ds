#!/usr/bin/env python3
"""Export unchanged original CARP CGrd/CGcn resources; private output only."""
import argparse,hashlib,json,math,struct,zlib
from pathlib import Path
from street_systems_export import network
SOURCE='73d4a98efcd366e6dc1e13a3fdc1f1494e8763edac05b7f911dc66b62c2c072d'
def build(source):
 raw=source.read_bytes()
 if hashlib.sha256(raw).hexdigest()!=SOURCE:raise ValueError('Unexpected original L2RA source')
 _,_,_=network(raw);base=raw.index(b'CARP');entries={}
 for tag in (b'CGrd',b'CGcn'):
  hits=[at for at in range(base,base+256,16) if raw[at:at+4]==tag]
  if len(hits)!=1:raise ValueError('Missing unique original grid directory entry')
  at=hits[0];_,flags,count,relative=struct.unpack_from('>4sIII',raw,at);size=flags&0x1fffffff;start=at+relative
  if flags>>29!=2 or start<base+192 or start+size>len(raw):raise ValueError('Invalid original relative grid array')
  entries[tag.decode()]=dict(entry_offset=at,data_offset=start,count=count,bytes=size,sha256=hashlib.sha256(raw[start:start+size]).hexdigest())
 h=entries['CGrd'];c=entries['CGcn']
 if h['bytes']!=36 or h['count']!=1:raise ValueError('Unexpected CGrd layout')
 header=raw[h['data_offset']:h['data_offset']+32];origin=struct.unpack_from('>4f',header);size,inverse,rows,columns=struct.unpack_from('>2f2I',header,16)
 if not all(math.isfinite(x) for x in (*origin,size,inverse)) or size<=0 or inverse!=struct.unpack('>f',struct.pack('>f',1/size))[0] or not 0<rows*columns<=65536:raise ValueError('Invalid grid dimensions')
 cells=raw[c['data_offset']:c['data_offset']+c['bytes']];mapping=[0]*(rows*columns);at=0;nodes=0;roads=0;start=128+len(mapping)*4
 while at<len(cells):
  if at+20>len(cells):raise ValueError('Truncated CGcn node')
  cell=struct.unpack_from('>H',cells,at+4)[0];counts=cells[at+8:at+12];offsets=struct.unpack_from('>4H',cells,at+12)
  if cell>=len(mapping) or mapping[cell] or list(offsets)!=[sum(counts[:i])*4 for i in range(4)]:raise ValueError('Invalid original grid node')
  mapping[cell]=start+at;at+=20+sum(counts)*4;nodes+=1;roads+=counts[3]
 if at!=len(cells) or nodes!=c['count']:raise ValueError('Original CGcn extent/count differs')
 out=bytearray(128);out.extend(struct.pack('<'+str(len(mapping))+'I',*mapping));out.extend(cells)
 struct.pack_into('<4s9I',out,0,b'NRG1',1,len(out),0,columns,rows,nodes,128,start,len(cells));out[64:96]=header;out[96:128]=bytes.fromhex(SOURCE)
 struct.pack_into('<I',out,12,zlib.crc32(out[16:]))
 report=dict(source_sha256=SOURCE,sha256=hashlib.sha256(out).hexdigest(),bytes=len(out),columns_x=columns,rows_z=rows,nodes=nodes,static_road_references=roads,origin=origin,cell_size=size,source_entries=entries,
  limits=['Static original grid and category3 road refs only; dynamic object list updates remain separate','FindNodesBox/radius query is distinct from full FindNodes min/max-segment intersection overload'])
 return bytes(out),report
if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__)
 for name in ('l2ra','output','report'):p.add_argument('--'+name,type=Path,required=True)
 a=p.parse_args();data,report=build(a.l2ra);a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_bytes(data);a.report.parent.mkdir(parents=True,exist_ok=True);a.report.write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
