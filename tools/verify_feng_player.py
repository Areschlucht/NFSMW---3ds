#!/usr/bin/env python3
"""Compare one-object original UI playback with original UpdateObject code.

Original message effects and group/list/movie finalizers are outside this
numeric fixture. Original event-range filtering has a separate message oracle.
"""
import argparse
import ctypes as C
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import tempfile
from frontend_fng_layout import parse_package
from verify_feng_package import Package, Object, configure
from verify_feng_key import Reference, Math
from verify_feng_state import Scratch, be_state
from vehicle_dolphin_frsqrte import DolphinFrsqrteReference
from build_feng_math import build_feng_math
from unicorn import ppc_const as R


class Cache(C.Structure):
    _fields_=[('first_delta',C.c_uint32*4),('override_first',C.c_bool),('fast',C.c_bool)]


class Player(C.Structure):
    _fields_=[('script_id',C.c_uint32),('flags',C.c_uint32),('hold_dirty_flags',C.c_uint32),
              ('time_units',C.c_int32),('track_count',C.c_uint32),('initialized',C.c_bool),('tracks',Cache*8)]


class Event(C.Structure):
    _fields_=[(name,C.c_uint32) for name in ('script_id','event_id','target','time_units')]


class Events(C.Structure):
    _fields_=[('data',C.POINTER(Event)),('capacity',C.c_size_t),('count',C.c_size_t)]


class Pack(C.Structure):
    _fields_=[('data',C.c_void_p),('bytes',C.c_size_t)]


class PlayerReference(Reference):
    def __init__(self,raw,oracle):
        super().__init__(raw,oracle)
        self.extra_allowed+=((0x80182288,0x80182420),(0x80183214,0x80183254),
            (0x80189068,0x801893c4),(0x80190940,0x80190978),
            (0x8018fec8,0x8018ffb0),(0x8018a5cc,0x8018ac5c),
            (0x8018c4b0,0x8018c4f8))

    def prepare(self,obj):
        u=self.u;state=bytes.fromhex(obj['static']['raw_hex']);self.size=len(state)
        u.mem_write(0x60006000,be_state(state))
        body=bytearray(128)
        # Primitive type excludes the separate group/list/movie finalizers.
        struct.pack_into('>II',body,0x18,2,obj['flags'])
        struct.pack_into('>I',body,0x2c,0x60006000)
        u.mem_write(0x60000100,bytes(body))
        package=bytearray(128);struct.pack_into('>I',package,0x14,1)
        u.mem_write(0x60000300,bytes(package));u.mem_write(0x8041d158,bytes(4))
        self.addresses={s['id']:0x60020000+i*64 for i,s in enumerate(obj['scripts'])}
        self.by_address={v:k for k,v in self.addresses.items()};self.tracks={}
        node=0x60010000;track_at=0x60008000
        for script in obj['scripts']:
            packet=bytearray(64);self.tracks[script['id']]=track_at
            struct.pack_into('>iiIII',packet,12,script['length_time_units'],0,script['flags'],self.addresses.get(script.get('chain_to_id'),0),len(script['tracks']))
            struct.pack_into('>I',packet,0x20,track_at);struct.pack_into('>I',packet,0x30,script['id'])
            u.mem_write(self.addresses[script['id']],bytes(packet))
            for track in script['tracks']:
                slot=bytearray(56);slot[:4]=bytes(track[k] for k in ('parameter_type','parameter_size','interpolation','action'))
                struct.pack_into('>I',slot,4,track['length_time_units']<<8|track['offset_bytes']//4)
                base=track['keys'][0];words=list(struct.unpack('<'+'I'*(len(bytes.fromhex(base['raw_hex']))//4),bytes.fromhex(base['raw_hex'])))
                struct.pack_into('>i4I',slot,20,base['time_units'],*(words+[0]*(4-len(words))))
                first=node;previous=0;deltas=track['keys'][1:]
                for j,key in enumerate(deltas):
                    words=list(struct.unpack('<'+'I'*(len(bytes.fromhex(key['raw_hex']))//4),bytes.fromhex(key['raw_hex'])))
                    nxt=node+32 if j+1<len(deltas) else 0
                    u.mem_write(node,struct.pack('>IIIi4I',nxt,previous,0,key['time_units'],*(words+[0]*(4-len(words)))))
                    previous=node;node+=32
                if deltas:struct.pack_into('>II',slot,44,first,previous)
                u.mem_write(track_at,bytes(slot));track_at+=56
        assert node<=0x60020000 and track_at<=0x60010000
        self.select(0x1744b3)
        script=next(s for s in obj['scripts'] if s['id']==0x1744b3)
        for i in range(len(script['tracks'])):
            for reg,value in ((R.UC_PPC_REG_3,self.addresses[script['id']]),(R.UC_PPC_REG_4,i),(R.UC_PPC_REG_5,0),(R.UC_PPC_REG_6,0x60000100)):u.reg_write(reg,value)
            self.call(0x80182288)

    def select(self,ident):
        u=self.u;u.reg_write(R.UC_PPC_REG_3,0x60000100);u.reg_write(R.UC_PPC_REG_4,self.addresses[ident]);self.call(0x80189398)
        u.mem_write(self.addresses[ident]+0x10,bytes(4))

    def step(self,delta):
        u=self.u;u.mem_write(0x60000340,struct.pack('>i',delta))
        for reg,value in ((R.UC_PPC_REG_3,0x60000300),(R.UC_PPC_REG_4,0x60000100),(R.UC_PPC_REG_5,delta&0xffffffff)):u.reg_write(reg,value)
        self.call(0x8018a5cc)

    def compare(self,player,state,context):
        u=self.u;current=struct.unpack('>I',bytes(u.mem_read(0x60000154,4)))[0]
        ident=self.by_address[current];time=struct.unpack('>i',bytes(u.mem_read(current+0x10,4)))[0]
        flags=struct.unpack('>I',bytes(u.mem_read(0x6000011c,4)))[0]
        if ident!=player.script_id or time!=player.time_units or flags!=player.flags:
            raise AssertionError((context,'player',(hex(ident),time,hex(flags)),(hex(player.script_id),player.time_units,hex(player.flags))))
        actual=bytes(u.mem_read(0x60006000,self.size));expected=be_state(state)
        if actual!=expected:
            raise AssertionError((context,'data',[(at,actual[at:at+4].hex(),expected[at:at+4].hex()) for at in range(0,self.size,4) if actual[at:at+4]!=expected[at:at+4]][:8]))
        for i in range(player.track_count):
            action=bytes(u.mem_read(self.tracks[ident]+i*56+3,1))[0]
            assert bool(action&128)==player.tracks[i].fast,(context,'fast',i)


def verify(args):
    raw=args.dol.read_bytes();assert hashlib.sha256(raw).hexdigest()=='33c5eae699f871beac059b6932475cad5e9f610bb2b2298e046d043757b94166'
    root=Path(__file__).resolve().parents[1]
    counts=dict(packages=0,objects=0,steps=0,selections=0,pending_rollbacks=0)
    with tempfile.TemporaryDirectory(prefix='mw-fe-player-') as tmp,DolphinFrsqrteReference(args.dolphin_reference) as oracle:
        library=Path(tmp)/'player.so';sources=['mw_feng_player.c','mw_feng_messages.c','mw_feng_package.c','mw_feng_state.c','mw_feng_key.c','mw_feng_math.c','mw_original_camera_placement.c','mw_gekko_math.c']
        subprocess.run(['cc','-shared','-fPIC','-O2','-Wall','-Wextra','-Werror','-ffp-contract=off','-I'+str(root/'include'),*[str(root/'source_bmw'/s) for s in sources],'-lm','-o',str(library)],check=True)
        lib=C.CDLL(str(library));configure(lib)
        lib.mw_feng_player_initialize.argtypes=[C.POINTER(Player),C.POINTER(Object),C.POINTER(Math),C.c_void_p,C.c_size_t,C.POINTER(Scratch)];lib.mw_feng_player_initialize.restype=C.c_int
        lib.mw_feng_player_select.argtypes=[C.POINTER(Player),C.POINTER(Object),C.c_uint32,C.c_bool,C.c_void_p,C.c_size_t];lib.mw_feng_player_select.restype=C.c_int
        lib.mw_feng_player_step.argtypes=[C.POINTER(Player),C.POINTER(Object),C.c_int32,C.POINTER(Math),C.c_void_p,C.c_size_t,C.POINTER(Scratch),C.POINTER(Events)];lib.mw_feng_player_step.restype=C.c_int
        lib.mw_feng_math_open.argtypes=[C.POINTER(Pack),C.c_void_p,C.c_size_t];lib.mw_feng_math_open.restype=C.c_bool
        lib.mw_feng_math_bind.argtypes=[C.POINTER(Pack),C.POINTER(Math)];lib.mw_feng_math_bind.restype=C.c_bool
        packed=build_feng_math(raw);pack_bytes=C.create_string_buffer(packed);pack=Pack();math=Math()
        assert lib.mw_feng_math_open(C.byref(pack),pack_bytes,len(packed)) and lib.mw_feng_math_bind(C.byref(pack),C.byref(math))
        ref=PlayerReference(raw,oracle);seen=set()
        paths=[]
        for path in sorted(args.directory.glob('*.fng')):
            data=path.read_bytes();digest=hashlib.sha256(data).hexdigest()
            if digest in seen:continue
            seen.add(digest);paths.append(path);expected=parse_package(data);buf=C.create_string_buffer(data);package=Package();assert lib.mw_feng_package_open(C.byref(package),buf,len(data))
            ranked=sorted(range(len(expected['objects'])),key=lambda i:(
                -sum(t['interpolation']==3 for s in expected['objects'][i]['scripts'] for t in s['tracks']),
                -sum(bool(s.get('events')) or bool(s.get('chain_to_id')) or bool(s['flags']&3) for s in expected['objects'][i]['scripts']),i))
            selected=set([0]+ranked[:max(0,args.per_package-1)])
            for oi,obj in enumerate(expected['objects']):
                if oi not in selected:continue
                if counts['objects']>=args.objects:break
                if max((len(s['tracks']) for s in obj['scripts']),default=0)>8:continue
                view=Object();assert lib.mw_feng_object(C.byref(package),oi,C.byref(view))
                player=Player();output=C.create_string_buffer(view.static_data.bytes);staging=C.create_string_buffer(view.static_data.bytes);keys=C.create_string_buffer(20*256);scratch=Scratch(C.addressof(staging),len(staging),C.addressof(keys),256)
                status=lib.mw_feng_player_initialize(C.byref(player),C.byref(view),C.byref(math),output,len(output),C.byref(scratch));assert status==1,(path,oi,'init',status)
                ref.prepare(obj);ref.compare(player,output.raw,(path.name,oi,'init'))
                # Exercise authored INIT chains, other scripts and interruption.
                for step in range(24):
                    if step in (8,16) and len(obj['scripts'])>1:
                        target=obj['scripts'][(oi+step//8)%len(obj['scripts'])]['id']
                        assert lib.mw_feng_player_select(C.byref(player),C.byref(view),target,True,output,len(output))==1
                        ref.select(target);ref.compare(player,output.raw,(path.name,oi,step,'select'));counts['selections']+=1
                    delta=(0,20,40,120,400,1600,-10,17)[step%8]
                    before=bytes(player),output.raw
                    status=lib.mw_feng_player_step(C.byref(player),C.byref(view),delta,C.byref(math),output,len(output),C.byref(scratch),None)
                    if status==-4:
                        assert (bytes(player),output.raw)==before;counts['pending_rollbacks']+=1
                        storage=(Event*256)();events=Events(storage,256,0)
                        status=lib.mw_feng_player_step(C.byref(player),C.byref(view),delta,C.byref(math),output,len(output),C.byref(scratch),C.byref(events))
                        assert events.count>0
                    assert status==1,(path,oi,step,status)
                    ref.step(delta);ref.compare(player,output.raw,(path.name,oi,step));counts['steps']+=1
                counts['objects']+=1
            counts['packages']+=1
            if counts['objects']>=args.objects:break
        harness_source=Path(tmp)/'faults.c';harness_source.write_text(FAULT_HARNESS)
        harness=Path(tmp)/'faults';math_file=Path(tmp)/'feng-math.nmt';math_file.write_bytes(packed)
        subprocess.run(['cc','-std=c11','-O1','-g','-fsanitize=address,undefined','-fno-omit-frame-pointer','-no-pie','-ffp-contract=off','-Wall','-Wextra','-Werror','-I'+str(root/'include'),*[str(root/'source_bmw'/s) for s in sources],str(harness_source),'-lm','-o',str(harness)],check=True)
        subprocess.run([str(harness),str(math_file),*map(str,paths)],check=True)
    return {'schema':1,'compared':counts,'bit_mismatches':0,'native_math':True,
            'asan_ubsan':True,
            'scope':'Original one-object UpdateObject/UpdateObjectTracks/SetupMoveTo numeric playback; message callback effects and type finalizers excluded'}


FAULT_HARNESS=r'''
#include "mw_feng_player.h"
#include "mw_feng_math.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned long steps,pending;
static unsigned char *read_file(const char *path,size_t *size){FILE*f=fopen(path,"rb");assert(f);assert(!fseek(f,0,SEEK_END));long n=ftell(f);assert(n>0);rewind(f);*size=(size_t)n;unsigned char*data=malloc(*size);assert(data&&fread(data,1,*size,f)==*size);assert(!fclose(f));return data;}
static void check(const char *path,const MwFengKeyMath *math){
 size_t bytes;unsigned char *data=read_file(path,&bytes);MwFengPackage package;assert(mw_feng_package_open(&package,data,bytes));
 for(uint32_t i=0;i<package.object_count&&i<4;i++){
  MwFengObject object;assert(mw_feng_object(&package,i,&object));size_t size=object.static_data.bytes;
  unsigned char output[4096+32],saved[4096+32],stage[4096];MwFengKey keys[256];MwFengPlayerEvent storage[256];
  memset(output,0xa5,sizeof output);MwFengStateScratch scratch={stage,sizeof stage,keys,256};MwFengPlayer player;
  assert(mw_feng_player_initialize(&player,&object,math,output+16,size,&scratch)==1);
  MwFengPlayer before=player;assert(mw_feng_player_select(&player,&object,player.script_id,false,output+16,size)==1);assert(!memcmp(&player,&before,sizeof player));
  memcpy(saved,output,sizeof output);assert(mw_feng_player_step(&player,&object,INT_MAX,math,output+16,size,&scratch,NULL)==0);assert(!memcmp(output,saved,sizeof output)&&!memcmp(&player,&before,sizeof player));
  MwFengStateScratch bad=scratch;bad.staging=output+16;assert(mw_feng_player_step(&player,&object,20,math,output+16,size,&bad,NULL)==0);assert(!memcmp(output,saved,sizeof output)&&!memcmp(&player,&before,sizeof player));
  bad=scratch;bad.staging=&player;assert(mw_feng_player_step(&player,&object,20,math,output+16,size,&bad,NULL)==0);assert(!memcmp(output,saved,sizeof output)&&!memcmp(&player,&before,sizeof player));
  for(unsigned k=0;k<32;k++){
   if(k==16&&object.script_count>1){MwFengScriptView script;assert(mw_feng_object_script(&object,1,&script));assert(mw_feng_player_select(&player,&object,script.id,true,output+16,size)==1);}
   before=player;memcpy(saved,output,sizeof output);int32_t delta=(int32_t[]){0,20,400,1600,-10,40,120,17}[k%8];
   int status=mw_feng_player_step(&player,&object,delta,math,output+16,size,&scratch,NULL);
   if(status==MW_FENG_PLAYER_EVENTS_PENDING){
    assert(!memcmp(output,saved,sizeof output)&&!memcmp(&player,&before,sizeof player));
    memset(storage,0x5a,sizeof storage);MwFengPlayerEvents queue={storage,0,0};
    assert(mw_feng_player_step(&player,&object,delta,math,output+16,size,&scratch,&queue)==MW_FENG_PLAYER_EVENTS_PENDING&&queue.count>0);
    for(size_t n=0;n<sizeof storage;n++)assert(((unsigned char*)storage)[n]==0x5a);
    assert(!memcmp(output,saved,sizeof output)&&!memcmp(&player,&before,sizeof player));
    queue.capacity=256;status=mw_feng_player_step(&player,&object,delta,math,output+16,size,&scratch,&queue);assert(queue.count>0);pending++;
   }
   assert(status==1);for(unsigned n=0;n<16;n++)assert(output[n]==0xa5&&output[16+size+n]==0xa5);steps++;
  }
 }
 free(data);
}
int main(int argc,char**argv){assert(argc>2);size_t bytes;unsigned char *data=read_file(argv[1],&bytes);MwFengMathPack pack;MwFengKeyMath math;assert(mw_feng_math_open(&pack,data,bytes)&&mw_feng_math_bind(&pack,&math));for(int i=2;i<argc;i++)check(argv[i],&math);assert(pending);printf("FEng player sanitizer: %lu steps, %lu pending-event rollbacks, guards/overlap/clock validation passed.\n",steps,pending);free(data);return 0;}
'''


def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--dol',type=Path,required=True);p.add_argument('--directory',type=Path,required=True);p.add_argument('--dolphin-reference',type=Path,required=True);p.add_argument('--objects',type=int,default=10000);p.add_argument('--per-package',type=int,default=4);p.add_argument('--output',type=Path);args=p.parse_args();result=verify(args)
    if args.output:args.output.parent.mkdir(parents=True,exist_ok=True);args.output.write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps(result))


if __name__=='__main__':main()
