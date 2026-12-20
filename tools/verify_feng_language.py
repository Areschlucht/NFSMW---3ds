#!/usr/bin/env python3
"""Check every original English string against unpatched histogram decoding."""
import argparse
import ctypes as C
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import tempfile
import zlib
from build_feng_language import build_feng_language,unpack_string
from build_frontend_scene import HASHES
from race_display_text import language_entries
from map_recovery_contact_reference import OriginalContactReference
from unicorn import ppc_const as R


class Pack(C.Structure):
    _fields_=[('data',C.c_void_p),('bytes',C.c_size_t)]


def verify(dol, english):
    raw=dol.read_bytes(); text=english.read_bytes()
    if hashlib.sha256(raw).hexdigest()!=HASHES['dol']:raise ValueError('Wrong original executable')
    entries=language_entries(text); blob=build_feng_language(text)
    hist=struct.unpack_from('<I',text,8)[0]+8;count=struct.unpack_from('<I',text,hist)[0]
    table=struct.unpack_from('<'+str(count)+'H',text,hist+4)
    ref=OriginalContactReference(raw,None);ref.extra_allowed=((0x8015cebc,0x8015cf70),)
    u=ref.u;u.reg_write(R.UC_PPC_REG_2,0x80516dc0);u.reg_write(R.UC_PPC_REG_13,0x80506dc0)
    u.mem_write(0x8041c460,bytes(4));u.mem_write(0x60000000,struct.pack('>I'+str(count)+'H',count,*table))
    root=Path(__file__).resolve().parents[1]
    with tempfile.TemporaryDirectory(prefix='mw-language-') as tmp:
        library=Path(tmp)/'native.so'
        subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-shared','-fPIC','-I'+str(root/'include'),str(root/'source_bmw/mw_feng_language.c'),'-o',str(library)],check=True)
        lib=C.CDLL(str(library));lib.mw_feng_language_open.argtypes=[C.POINTER(Pack),C.c_void_p,C.c_size_t];lib.mw_feng_language_open.restype=C.c_bool
        lib.mw_feng_language_copy.argtypes=[C.POINTER(Pack),C.c_uint32,C.POINTER(C.c_uint16),C.c_size_t,C.POINTER(C.c_size_t)];lib.mw_feng_language_copy.restype=C.c_bool
        data=C.create_string_buffer(blob);pack=Pack();assert lib.mw_feng_language_open(C.byref(pack),data,len(blob))
        for key,row in entries.items():
            codes=unpack_string(row['raw'],table);assert len(codes)<4096
            u.mem_write(0x60001000,row['raw']+b'\0');u.mem_write(0x60004000,b'\xa5'*(len(codes)*2+4))
            for reg,value in ((3,0x60000000),(4,0x60004000),(5,len(codes)+1),(6,0x60001000)):
                u.reg_write(R.UC_PPC_REG_0+reg,value)
            u.reg_write(R.UC_PPC_REG_1,0x7000ff00);u.reg_write(R.UC_PPC_REG_LR,0x6000fff0)
            u.emu_start(0x8015cebc,0x6000fff0,count=100000)
            assert u.reg_read(R.UC_PPC_REG_PC)==0x6000fff0
            expected=struct.pack('>'+str(len(codes)+1)+'H',*codes,0)
            assert bytes(u.mem_read(0x60004000,len(expected)))==expected,hex(key)
            out=(C.c_uint16*(len(codes)+1))();length=C.c_size_t(0xdead)
            assert lib.mw_feng_language_copy(C.byref(pack),key,out,len(out),C.byref(length))
            assert list(out)==codes+[0] and length.value==len(codes)
            before=bytes(out);length.value=0xdead
            assert not lib.mw_feng_language_copy(C.byref(pack),key,out,len(codes),C.byref(length))
            assert bytes(out)==before and length.value==0xdead
        missing=0
        for key in range(500):
            if key in entries:continue
            out=(C.c_uint16*4)(11,12,13,14);length=C.c_size_t(15)
            assert not lib.mw_feng_language_copy(C.byref(pack),key,out,4,C.byref(length))
            assert list(out)==[11,12,13,14] and length.value==15;missing+=1
        previous=bytes(pack);rejected=0
        for size in range(len(blob)):
            assert not lib.mw_feng_language_open(C.byref(pack),data,size)
            assert bytes(pack)==previous;rejected+=1
        for offset,value in ((16,0),(20,63),(24,16),(28,64),(32,0),(64+4,0),(64+8,65535)):
            bad=bytearray(blob);struct.pack_into('<I',bad,offset,value);struct.pack_into('<I',bad,12,zlib.crc32(bad[16:]));b=C.create_string_buffer(bytes(bad))
            assert not lib.mw_feng_language_open(C.byref(pack),b,len(blob));assert bytes(pack)==previous;rejected+=1
        return {'strings':len(entries),'non_ascii_packed_strings':sum(any(c>=128 for c in r['raw']) for r in entries.values()),'bit_mismatches':0,'missing_labels_rejected':missing,'malformed_packs_rejected':rejected,'short_output_cases':len(entries),'scope':'Original English histogram unpacking and native label lookup; no markup, font layout, menu controller or rendering'}


def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--dol',type=Path,required=True);p.add_argument('--english',type=Path,required=True);p.add_argument('--output',type=Path,required=True)
    a=p.parse_args();r=verify(a.dol,a.english);a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_text(json.dumps(r,indent=2)+'\n');print(json.dumps(r))


if __name__=='__main__':main()
