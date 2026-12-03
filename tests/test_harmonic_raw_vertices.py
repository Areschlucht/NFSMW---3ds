#!/usr/bin/env python3
"""Validate emitted raw sidecars against original array bytes and native NFM.

Usage: test_harmonic_raw_vertices.py PRIVATE_OUTPUT STAGE CANDIDATES BMW_GEOMETRY
Original inputs and generated sidecars stay private.
"""
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import zlib

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from car_geometry_expanded import unique_children


def sha(b):return hashlib.sha256(b).hexdigest()


def verify(output,stage,candidates,bmw):
    manifest=json.loads((output/'manifest.json').read_text());entries=json.loads((candidates/'manifest.json').read_text())['entries'];counts={}
    with tempfile.TemporaryDirectory(prefix='nfsmw-harmonic-raw-')as td:
        binary=Path(td)/'test'
        subprocess.run(['cc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror','-pedantic','-ffp-contract=off','-fsanitize=address,undefined','-fno-omit-frame-pointer','-no-pie','-I'+str(ROOT/'include'),str(ROOT/'tests/test_harmonic_raw_vertices.c'),str(ROOT/'source_bmw/nfs_scene.c'),'-lm','-o',str(binary)],check=True)
        for car in manifest['cars']:
            name=car['id'];directory=output/name;report=json.loads((directory/'manifest.json').read_text());packet=(directory/'body.nhr').read_bytes()
            if name=='BMWM3GTRE46':source=bmw.read_bytes();mesh=stage
            else:
                entry=next(x for x in entries if x['candidate_name']==f'CARS\\{name}\\GEOMETRY.BIN');source=(candidates/entry['file']).read_bytes();assert sha(source)==entry['sha256'];mesh=stage/'cars'/name
            body=(mesh/'body.nfm').read_bytes();rig=(mesh/'wheels.nwa').read_bytes()
            assert packet[:4]==b'NHR1'and len(packet)==struct.unpack_from('<I',packet,8)[0]and zlib.crc32(packet[16:])==struct.unpack_from('<I',packet,12)[0]
            assert packet[64:96].hex()==sha(source)and packet[96:128].hex()==sha(body)and packet[128:160].hex()==sha(rig)
            nv,np,ps,vs,pa,va=struct.unpack_from('<6I',packet,16);assert(ps,vs,pa,va)==(256,32,160,160+np*256)
            parts=[]
            for i in range(np):
                part=packet[pa+i*256:pa+(i+1)*256];off,size,wheel,flags=struct.unpack_from('<4I',part,48)
                fields=unique_children(source,off+8,off+size);h,he=fields[0x134011]
                assert part[:48].split(b'\0',1)[0]==source[h+168:he].split(b'\0',1)[0]
                assert part[64:128]==source[h+72:h+136]
                g,ge=fields[0x80134100];leaves=unique_children(source,g+8,ge);meta=(leaves[0x134800][0]+23)&~15;blob=(leaves[0x134802][0]+39)&~31
                po,no=struct.unpack_from('>2I',source,meta+12)
                parts.append((blob+po,blob+no))
            aliases={};conflicts=0;different_channels=0
            for i in range(nv):
                values=struct.unpack_from('<3h3bBH2I6H',packet,va+i*32)
                xyz=values[:3];normal=values[3:6];pad,part,selected,original=values[6:10];pi,ni,c0,c1,uv,desc=values[10:]
                assert pad==0 and part<np and desc>>8==22
                po,no=parts[part]
                assert tuple(xyz)==struct.unpack_from('>3h',source,po+pi*6)
                assert tuple(normal)==struct.unpack_from('>3b',source,no+ni*4)
                key=(part,original,c0);value=(pi,ni)
                if key in aliases and aliases[key]!=value:conflicts+=1
                aliases.setdefault(key,value);different_channels+=c0!=c1
            subprocess.run([str(binary),str(directory/'body.nhr'),str(mesh/'body.nfm'),*[repr(v)for v in report['normalization_center_viewer']],repr(report['normalization_half_extent'])],check=True)
            counts[name]=dict(vertices=nv,original_raw_position_normal_copies=nv,native_position_normal_bitwise_matches=nv,different_original_colour_indices=different_channels,colour_cache_alias_input_conflicts=conflicts)
    result=dict(schema=1,cars=counts,total_vertices=sum(x['vertices']for x in counts.values()),native_reader_sanitizers=True)
    (output/'verification.json').write_text(json.dumps(result,indent=2)+'\n');return result


if __name__=='__main__':print(json.dumps(verify(*map(Path,sys.argv[1:])),indent=2))
