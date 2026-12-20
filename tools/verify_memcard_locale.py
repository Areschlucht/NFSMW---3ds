#!/usr/bin/env python3
"""Check original GC memory-card locale lookup and bounded native copying."""
import argparse
import ctypes as C
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import tempfile
from map_recovery_contact_reference import OriginalContactReference
from unicorn import ppc_const as R

SOURCE_SHA='7d6011941609a0f2c77ba2be53ed0af3a6cfb1a02306628dccafdb21461b8df8'
DOL_SHA='33c5eae699f871beac059b6932475cad5e9f610bb2b2298e046d043757b94166'


class Locale(C.Structure):
    _fields_=[('data',C.c_void_p),('bytes',C.c_size_t)]


def original_strings(raw,source):
    ref=OriginalContactReference(raw,None)
    ref.extra_allowed=((0x8039917c,0x80399560),(0x8039bd88,0x8039be20))
    u=ref.u;u.reg_write(R.UC_PPC_REG_13,0x80506dc0);u.reg_write(R.UC_PPC_REG_2,0x80516dc0);u.mem_write(0x60000000,source)
    def call(address,args):
        u.reg_write(R.UC_PPC_REG_1,0x7000ff00);u.reg_write(R.UC_PPC_REG_LR,0x6000fff0)
        for i,value in enumerate(args):u.reg_write(R.UC_PPC_REG_3+i,value)
        u.emu_start(address,0x6000fff0,count=500000)
        if u.reg_read(R.UC_PPC_REG_PC)!=0x6000fff0:raise ValueError('Original locale reader budget')
        return u.reg_read(R.UC_PPC_REG_3)
    # Original LoadLocale creates native-endian strings, selects language0.
    call(0x8039944c,[0x60000000,1]);call(0x80399254,[0x60000000,0,0])
    result={}
    for ident in [*range(1,41),0,41,65535]:
        address=call(0x80399310,[0x60000000,ident])
        if not address:
            result[ident]=None;continue
        if not 0x60000000<=address<0x60000000+len(source):raise ValueError('Original locale pointer escaped')
        units=[]
        for i in range(1024):
            unit=struct.unpack('>H',bytes(u.mem_read(address+i*2,2)))[0]
            if not unit:break
            units.append(unit)
        else:raise ValueError('Original locale string budget')
        result[ident]=units
    return result


def verify(args):
    source=args.locale.read_bytes();raw=args.dol.read_bytes()
    if hashlib.sha256(source).hexdigest()!=SOURCE_SHA or hashlib.sha256(raw).hexdigest()!=DOL_SHA:raise ValueError('Wrong original inputs')
    expected=original_strings(raw,source);root=Path(__file__).resolve().parents[1]
    with tempfile.TemporaryDirectory(prefix='mw-card-locale-') as tmp:
        library=Path(tmp)/'locale.so';base=['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-pedantic','-I'+str(root/'include')]
        subprocess.run(base+['-fPIC','-shared',str(root/'source_bmw/mw_memcard_locale.c'),'-o',str(library)],check=True)
        lib=C.CDLL(str(library));lib.mw_memcard_locale_open.argtypes=[C.POINTER(Locale),C.c_void_p,C.c_size_t];lib.mw_memcard_locale_open.restype=C.c_bool
        lib.mw_memcard_locale_copy.argtypes=[C.POINTER(Locale),C.c_uint32,C.POINTER(C.c_uint16),C.c_size_t,C.POINTER(C.c_size_t)];lib.mw_memcard_locale_copy.restype=C.c_bool
        data=C.create_string_buffer(source);locale=Locale();assert lib.mw_memcard_locale_open(C.byref(locale),data,len(source))
        count=0;units=0
        for ident,wanted in expected.items():
            result=(C.c_uint16*1024)(*([0xa55a]*1024));length=C.c_size_t(0x9876)
            status=bool(lib.mw_memcard_locale_copy(C.byref(locale),ident,result,1024,C.byref(length)))
            if wanted is None:assert not status and list(result)==[0xa55a]*1024 and length.value==0x9876
            else:
                assert status and length.value==len(wanted) and list(result)[:length.value]==wanted and result[length.value]==0
                assert all(x==0xa55a for x in list(result)[length.value+1:]);count+=1;units+=len(wanted)
        harness_source=Path(tmp)/'faults.c';harness_source.write_text(FAULT_HARNESS);harness=Path(tmp)/'faults'
        subprocess.run(base+['-fsanitize=address,undefined','-fno-omit-frame-pointer','-no-pie',str(root/'source_bmw/mw_memcard_locale.c'),str(harness_source),'-o',str(harness)],check=True)
        subprocess.run([str(harness),str(args.locale)],check=True)
    return {'schema':1,'locale_sha256':SOURCE_SHA,'dol_sha256':DOL_SHA,'original_reader_strings':count,'utf16_units_compared':units,'missing_ids_compared':3,'bit_mismatches':0,'asan_ubsan':True,'scope':'Original LOCALE_create/setstate/getstrA returned strings compared as native UTF16; formatting and memory-card workflows are separate'}


FAULT_HARNESS=r'''
#include "mw_memcard_locale.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int main(int argc,char**argv){assert(argc==2);FILE*f=fopen(argv[1],"rb");assert(f);assert(!fseek(f,0,SEEK_END));long n=ftell(f);assert(n==5624);rewind(f);size_t bytes=(size_t)n;unsigned char*data=malloc(bytes),*bad=malloc(bytes);assert(data&&bad&&fread(data,1,bytes,f)==bytes);assert(!fclose(f));MwMemcardLocale locale;assert(mw_memcard_locale_open(&locale,data,bytes));MwMemcardLocale before=locale;
 for(size_t i=0;i<bytes;i++){assert(!mw_memcard_locale_open(&locale,data,i));assert(!memcmp(&locale,&before,sizeof locale));memcpy(bad,data,bytes);bad[i]^=1;assert(!mw_memcard_locale_open(&locale,bad,bytes));assert(!memcmp(&locale,&before,sizeof locale));}
 unsigned long capacities=0;
 for(uint32_t id=1;id<=40;id++){uint16_t out[1024];size_t length;assert(mw_memcard_locale_copy(&locale,id,out,1024,&length));size_t required=length+1;
  for(size_t capacity=0;capacity<required;capacity++){memset(out,0xa5,sizeof out);size_t saved=0x1234;assert(!mw_memcard_locale_copy(&locale,id,out,capacity,&saved)&&saved==0x1234);for(size_t i=0;i<1024;i++)assert(out[i]==0xa5a5);capacities++;}
  memset(out,0xa5,sizeof out);assert(mw_memcard_locale_copy(&locale,id,out,required,&length));for(size_t i=required;i<1024;i++)assert(out[i]==0xa5a5);
 }
 size_t length=0x1234;assert(!mw_memcard_locale_copy(&locale,37,(void*)data,1024,&length)&&length==0x1234);uint16_t out[1024];memset(out,0xa5,sizeof out);assert(!mw_memcard_locale_copy(&locale,37,out,1024,(void*)out));for(size_t i=0;i<1024;i++)assert(out[i]==0xa5a5);
 printf("Memory-card locale: %zu malformed/truncated inputs, %lu undersized copies and overlap cases passed under sanitizers.\n",bytes*2,capacities);free(bad);free(data);return 0;}
'''


def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--dol',type=Path,required=True);p.add_argument('--locale',type=Path,required=True);p.add_argument('--output',type=Path);args=p.parse_args();result=verify(args)
    if args.output:args.output.parent.mkdir(parents=True,exist_ok=True);args.output.write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps(result))


if __name__=='__main__':main()
