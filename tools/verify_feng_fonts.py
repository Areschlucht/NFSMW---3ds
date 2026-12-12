#!/usr/bin/env python3
"""Verify complete original font conversion, native bounds and original lookup.

Private source files and converted assets are inputs, never committed outputs.
Uses unpatched original BSearch/GetKern, not reconstructed upstream C++ stubs.
"""
import argparse
import ctypes
import hashlib
import json
from pathlib import Path
import random
import struct
import subprocess
import tempfile
import zlib
from build_feng_fonts import extract,SOURCES,HEADER,key,convert_font
from map_recovery_contact_reference import OriginalContactReference
from nfs_tpk import chunks
from unicorn import ppc_const as r

DOL_SHA='33c5eae699f871beac059b6932475cad5e9f610bb2b2298e046d043757b94166'

class Font(ctypes.Structure):_fields_=[('data',ctypes.c_void_p),('bytes',ctypes.c_size_t)]
class Glyph(ctypes.Structure):
    _fields_=[('unicode',ctypes.c_uint16),('width',ctypes.c_uint8),('height',ctypes.c_uint8),
              ('u',ctypes.c_uint16),('v',ctypes.c_uint16),('advance_y',ctypes.c_int8),
              ('offset_x',ctypes.c_int8),('offset_y',ctypes.c_int8),('kern_count',ctypes.c_uint8),
              ('kern_index',ctypes.c_uint16),('advance_x',ctypes.c_int16)]

class FontReference(OriginalContactReference):
    def __init__(self,raw):
        super().__init__(raw,None);self.extra_allowed=((0x80386b9c,0x80386cf4),)
    def source(self,font):
        if len(font)>0x5000:raise ValueError('Original font exceeds reference workspace')
        self.u.mem_write(0x60002000,font)
        self.glyph_offset=struct.unpack_from('>I',font,20)[0]
        self.glyph_count=struct.unpack_from('>H',font,10)[0]
    def call(self,address,args):
        u=self.u;u.reg_write(r.UC_PPC_REG_1,0x7000ff00);u.reg_write(r.UC_PPC_REG_LR,0x6000fff0)
        for i,value in enumerate(args):u.reg_write(r.UC_PPC_REG_3+i,value)
        u.emu_start(address,0x6000fff0,count=2000)
        if u.reg_read(r.UC_PPC_REG_PC)!=0x6000fff0:raise ValueError('Original font reference budget')
        return u.reg_read(r.UC_PPC_REG_3)
    def glyph(self,unicode):
        pointer=self.call(0x80386cb4,(unicode,0x60002000+self.glyph_offset,self.glyph_count,16))
        if not pointer:return None
        delta=pointer-(0x60002000+self.glyph_offset)
        if delta<0 or delta%16 or delta//16>=self.glyph_count:raise ValueError('Original glyph escaped table')
        return delta//16
    def kern(self,index,previous):
        result=self.call(0x80386c20,(0x60002000,0x60002000+self.glyph_offset+index*16,previous))
        return ctypes.c_int32(result).value

HARNESS=r'''
#include "mw_feng_font.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int main(int argc,char **argv){
    assert(argc>1);
    for(int file=1;file<argc;file++){
        FILE *f=fopen(argv[file],"rb");assert(f);assert(!fseek(f,0,SEEK_END));long end=ftell(f);assert(end>=416);rewind(f);
        size_t size=(size_t)end;unsigned char *raw=malloc(size);assert(raw&&fread(raw,1,size,f)==size);assert(!fclose(f));
        MwFengFont font={0};assert(mw_feng_font_open(&font,raw,size));
        MwFengFontInfo info;assert(mw_feng_font_info(&font,&info));unsigned found=0;
        for(unsigned code=0;code<=65535;code++){
            MwFengFontGlyph g;
            if(mw_feng_font_glyph(&font,(uint16_t)code,&g)){
                assert(g.unicode==code);found++;
                int32_t adjustment;assert(mw_feng_font_kerning(&font,(uint16_t)code,65535,&adjustment));
            }
        }
        assert(found==info.glyph_count);
        for(size_t cut=0;cut<size;cut++){
            unsigned char *copy=malloc(cut?cut:1);assert(copy);memcpy(copy,raw,cut);MwFengFont before=font;
            assert(!mw_feng_font_open(&font,copy,cut));assert(!memcmp(&font,&before,sizeof font));free(copy);
        }
        for(size_t i=0;i<size;i++){
            raw[i]^=1;MwFengFont before=font;assert(!mw_feng_font_open(&font,raw,size));
            assert(!memcmp(&font,&before,sizeof font));raw[i]^=1;
        }
        free(raw);
    }
    puts("Full Unicode lookup, exact-size truncation and byte corruption pass under ASan/UBSan.");return 0;
}
'''

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--globala',type=Path,required=True);p.add_argument('--frontvm',type=Path,required=True)
    p.add_argument('--resources',type=Path,required=True);p.add_argument('--fonts',type=Path,required=True)
    p.add_argument('--dol',type=Path,required=True);p.add_argument('--output',type=Path)
    a=p.parse_args();fonts=extract(a.globala,a.frontvm,a.resources);original={}
    for archive in (a.globala,a.frontvm):
        raw=archive.read_bytes()
        for kind,start,end in chunks(raw,0,len(raw)):
            if kind==0x30201:
                payload=raw[start+8:end];name=payload[:256].split(b'\0')[0].decode('ascii');original[name]=(payload,hashlib.sha256(raw).hexdigest())
    raw=a.dol.read_bytes()
    if hashlib.sha256(raw).hexdigest()!=DOL_SHA:raise ValueError('Unexpected original DOL')
    ref=FontReference(raw);root=Path(__file__).resolve().parents[1];rng=random.Random(479153)
    counts={'glyphs':0,'glyph_lookup_calls':0,'kerning_records':0,'kerning_calls':0,'rejections':0,'source_rejections':0,'state_words':0}
    with tempfile.TemporaryDirectory(prefix='mw-full-fonts-') as tmp:
        tmp=Path(tmp);so=tmp/'font.so';harness=tmp/'bounds.c';harness.write_text(HARNESS)
        flags=['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-pedantic','-fno-fast-math','-I'+str(root/'include')]
        subprocess.run([*flags,'-shared','-fPIC',str(root/'source_bmw/mw_feng_font.c'),'-lm','-o',str(so)],check=True)
        lib=ctypes.CDLL(str(so));lib.mw_feng_font_open.argtypes=[ctypes.POINTER(Font),ctypes.c_void_p,ctypes.c_size_t];lib.mw_feng_font_open.restype=ctypes.c_bool
        lib.mw_feng_font_glyph.argtypes=[ctypes.POINTER(Font),ctypes.c_uint16,ctypes.POINTER(Glyph)];lib.mw_feng_font_glyph.restype=ctypes.c_bool
        lib.mw_feng_font_kerning.argtypes=[ctypes.POINTER(Font),ctypes.c_uint16,ctypes.c_uint16,ctypes.POINTER(ctypes.c_int32)];lib.mw_feng_font_kerning.restype=ctypes.c_bool
        lib.mw_feng_font_state.argtypes=[ctypes.POINTER(Font),ctypes.c_uint,ctypes.POINTER(ctypes.c_uint32)];lib.mw_feng_font_state.restype=ctypes.c_bool
        paths=[]
        for name,(expected,record) in sorted(fonts.items()):
            path=a.fonts/f'{record["font_key"]}.nff';assert path.read_bytes()==expected;paths.append(str(path))
            buffer=ctypes.create_string_buffer(expected);font=Font();assert lib.mw_feng_font_open(ctypes.byref(font),buffer,len(expected))
            payload,archive_sha=original[name];source=payload[512:];ref.source(source)
            by_code={g['unicode']:i for i,g in enumerate(record['glyphs'])}
            for code in [*by_code,*[rng.randrange(65536) for _ in range(512)]]:
                i=ref.glyph(code);native=Glyph();found=lib.mw_feng_font_glyph(ctypes.byref(font),code,ctypes.byref(native))
                assert found==(i is not None),(name,code,i,found)
                if found:assert bytes(native)==struct.pack('<HBBHHbbbBHh',*struct.unpack_from('>HBBHHbbbBHh',source,128+i*16))
                counts['glyph_lookup_calls']+=1
            for i,g in enumerate(record['glyphs']):
                previous=[0,65,84,89,65535]
                previous.extend(k[0] for k in record['kerning_records'][g['kern_index']:g['kern_index']+g['kern_count']])
                for code in previous:
                    native=ctypes.c_int32(999);assert lib.mw_feng_font_kerning(ctypes.byref(font),g['unicode'],code,ctypes.byref(native))
                    assert native.value==ref.kern(i,code),(name,g['unicode'],code,native.value)
                    counts['kerning_calls']+=1
            for index,value in enumerate(record['font_states_raw']):
                native=ctypes.c_uint32();assert lib.mw_feng_font_state(ctypes.byref(font),index,ctypes.byref(native)) and native.value==value
                counts['state_words']+=1
            def reject(data):
                buffer=ctypes.create_string_buffer(bytes(data));before=bytes(font)
                assert not lib.mw_feng_font_open(ctypes.byref(font),buffer,len(data))
                assert bytes(font)==before;counts['rejections']+=1
            def corrupt(at,value,fmt='<I'):
                data=bytearray(expected);struct.pack_into(fmt,data,at,value);struct.pack_into('<I',data,12,zlib.crc32(data[16:]));reject(data)
            for at,value in ((88,0xffffffff),(92,0xffffffff),(96,0xffffffff),(100,0xffffffff),(104,0),(108,0),
                             (112,0x7f800000),(116,0x7fc00000),(124,0),(132,0),(152,0),(156,1),(80,1),(84,1)):
                corrupt(at,value)
            if record['glyph_count']>1:corrupt(HEADER+16,struct.unpack_from('<H',expected,HEADER)[0],'<H')
            corrupt(HEADER+4,65535,'<H')
            for i,g in enumerate(record['glyphs']):
                if g['kern_count']:
                    corrupt(HEADER+i*16+12,65535,'<H');break
            for g in record['glyphs']:
                if g['kern_count']>=2:
                    at=struct.unpack_from('<I',expected,100)[0]+g['kern_index']*4
                    corrupt(at+4,struct.unpack_from('<H',expected,at)[0],'<H');break
            # Original-source structural failures fail before output conversion.
            def source_reject(data):
                try:convert_font(bytes(data),archive_sha,a.resources)
                except (ValueError,struct.error,UnicodeError):counts['source_rejections']+=1
                else:raise AssertionError(('accepted bad original source',name))
            source_reject(payload[:600]);data=bytearray(payload);data[512:516]=b'BAD!';source_reject(data)
            data=bytearray(payload);struct.pack_into('>I',data,512+20,0xffffffff);source_reject(data)
            data=bytearray(payload);struct.pack_into('>H',data,512+128+16,record['glyphs'][0]['unicode']);source_reject(data)
            data=bytearray(payload);data[:256]=b'A'*256;source_reject(data)
            for g in record['glyphs']:
                if g['kern_count']>=2:
                    at=512+struct.unpack_from('>I',payload,512+24)[0]+4+g['kern_index']*4
                    data=bytearray(payload);data[at+4:at+6]=data[at:at+2];source_reject(data);break
            counts['glyphs']+=record['glyph_count'];counts['kerning_records']+=record['kern_count']
        exe=tmp/'bounds'
        subprocess.run([*flags,'-O1','-g','-fno-omit-frame-pointer','-fsanitize=address,undefined',str(harness),str(root/'source_bmw/mw_feng_font.c'),'-lm','-o',str(exe)],check=True)
        subprocess.run([str(exe),*paths],check=True)
    result={'schema':1,'format':'NFF1','fonts':3,**counts,'original_reference':'Unpatched80386CB4BSearch/80386C20GetKern',
            'mismatches':0,'sanitizers':'ASan+UBSan passed full Unicode scan, every byte truncation and corruption',
            'limits':'Full supplied three-font metrics and indexed kerning; excludes FEng text wrapping, language conversion, markup, justification and final rendering'}
    if a.output:a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps(result))

if __name__=='__main__':main()
