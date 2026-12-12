#!/usr/bin/env python3
"""Check every NHR2 flag against actual original eStripEntry bytes, privately."""
import hashlib
import json
from pathlib import Path
import struct
import sys
import zlib

def sha(b):return hashlib.sha256(b).hexdigest()

def verify(output,candidates,bmw,baseline):
    inventory=json.loads((candidates/'manifest.json').read_text())['entries'];counts={}
    for row in json.loads((output/'manifest.json').read_text())['cars']:
        name=row['id'];directory=output/name;manifest=json.loads((directory/'manifest.json').read_text())
        packet=(directory/'body.nhr').read_bytes();old=(baseline/name/'body.nhr').read_bytes()
        assert packet[:8]==b'NHR2\x02\0\0\0' and zlib.crc32(packet[16:])==struct.unpack_from('<I',packet,12)[0]
        assert old[:8]==b'NHR1\x01\0\0\0' and len(packet)==len(old)
        if name=='BMWM3GTRE46':source=bmw.read_bytes()
        else:
            item=next(x for x in inventory if x['candidate_name']==f'CARS\\{name}\\GEOMETRY.BIN')
            source=(candidates/item['file']).read_bytes();assert sha(source)==item['sha256']
        assert packet[16:64]==old[16:64] and packet[64:160]==old[64:160] and packet[64:96].hex()==sha(source)
        nv,np,ps,vs,pa,va=struct.unpack_from('<6I',packet,16)
        assert (ps,vs,pa,va)==(256,32,160,160+np*256) and packet[pa:va]==old[pa:va]
        descriptors=manifest['corner_source_descriptors'];assert len(descriptors)==nv
        enabled=disabled=0;values=set()
        for i in range(nv):
            v=packet[va+i*32:va+(i+1)*32];before=old[va+i*32:va+(i+1)*32]
            part=v[10];assert part<np and part==struct.unpack_from('<H',before,10)[0]
            assert v[:9]==before[:9] and v[12:]==before[12:]
            meta=manifest['parts'][part]['descriptors'][descriptors[i]]
            at=meta['offset'];original=source[at:at+16]
            assert original.hex()==meta['raw'] and len(original)==16
            flag=int.from_bytes(original[6:8],'big');assert flag==meta['source_strip_flags']==(v[9]|v[11]<<8)
            assert v[30]==original[12] and v[31]==original[13]
            values.add(flag)
            if flag&0x100:enabled+=1
            else:disabled+=1
        assert enabled and disabled
        counts[name]=dict(corners=nv,source_flags_exact=nv,compiled_environment_bit_set=enabled,
            compiled_environment_bit_clear=disabled,source_flag_values=[f'{v:04x}'for v in sorted(values)],
            original_geometry_sha256=sha(source),packet_sha256=sha(packet),unchanged_geometry_and_material_fields=True)
    result=dict(schema=1,cars=counts,total_source_flags=sum(x['source_flags_exact']for x in counts.values()),
        reference='Each original eStripEntry.Flags BE16 at descriptor+6, not VertexDescription or inferred material flags',
        limits=['This is the compiled source flag, before object/global/current-texture masking in eDataRender.Render',
            'Source packet material-enabled provenance does not establish final shader/texture/GPU parity'])
    (output/'strip-flags-verification.json').write_text(json.dumps(result,indent=2)+'\n');return result

if __name__=='__main__':
    if len(sys.argv)!=5:raise SystemExit('Usage: test_harmonic_raw_flags.py NHR2_DIRECTORY CANDIDATES BMW_GEOMETRY NHR1_BASELINE')
    print(json.dumps(verify(*map(Path,sys.argv[1:])),indent=2))
