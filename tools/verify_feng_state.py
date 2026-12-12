#!/usr/bin/env python3
"""Verify native original-object initialization and transactional script writes.

Original FNGs and USA executable remain caller-supplied private inputs. The
oracle executes the original package-reader INIT loop and FEKeyInterp wrappers,
including actual field offsets; it does not emulate a full frontend lifecycle.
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
from verify_feng_package import Package, Object, Script, configure
from verify_feng_key import Reference, Math, Scalar
from vehicle_dolphin_frsqrte import DolphinFrsqrteReference
from unicorn import ppc_const as R

DOL_SHA='33c5eae699f871beac059b6932475cad5e9f610bb2b2298e046d043757b94166'


class Scratch(C.Structure):
    _fields_ = [('staging', C.c_void_p), ('staging_bytes', C.c_size_t),
                ('keys', C.c_void_p), ('key_capacity', C.c_size_t)]


def be_state(state):
    return struct.pack('>'+str(len(state)//4)+'I', *struct.unpack('='+str(len(state)//4)+'I', state))


class StateReference(Reference):
    def __init__(self, raw, oracle):
        super().__init__(raw, oracle)
        self.extra_allowed += ((0x80182288, 0x80182420), (0x80183214, 0x80183254),
                               (0x8018c4b0, 0x8018c4f8))

    def prepare(self, state, script):
        self.u.mem_write(0x60006000, be_state(state))
        obj = bytearray(128); struct.pack_into('>I', obj, 0x2c, 0x60006000)
        self.u.mem_write(0x60000100, bytes(obj))
        parent = bytearray(128); struct.pack_into('>I', parent, 0x14, 0x60000100)
        self.u.mem_write(0x60000200, bytes(parent))
        packet = bytearray(64)
        struct.pack_into('>II', packet, 0x1c, len(script['tracks']), 0x60008000)
        self.u.mem_write(0x60000000, bytes(packet))
        node = 0x60010000
        for i, track in enumerate(script['tracks']):
            slot = bytearray(56)
            slot[:4] = bytes(track[key] for key in ('parameter_type', 'parameter_size', 'interpolation', 'action'))
            struct.pack_into('>I', slot, 4, track['length_time_units']<<8 | track['offset_bytes']//4)
            base = track['keys'][0]
            words = list(struct.unpack('<'+'I'*(len(bytes.fromhex(base['raw_hex']))//4), bytes.fromhex(base['raw_hex'])))
            struct.pack_into('>i4I', slot, 20, base['time_units'], *(words+[0]*(4-len(words))))
            previous = 0
            first = node
            deltas = track['keys'][1:]
            for j, key in enumerate(deltas):
                words = list(struct.unpack('<'+'I'*(len(bytes.fromhex(key['raw_hex']))//4), bytes.fromhex(key['raw_hex'])))
                nxt = node+32 if j+1<len(deltas) else 0
                self.u.mem_write(node, struct.pack('>IIIi4I', nxt, previous, 0, key['time_units'], *(words+[0]*(4-len(words)))))
                previous = node; node += 32
            if deltas:
                struct.pack_into('>II', slot, 44, first, previous)
            self.u.mem_write(0x60008000+i*56, bytes(slot))
        if node > 0x60030000:
            raise ValueError('Original reference key storage budget')

    def initialize(self, state, script):
        self.prepare(state, script)
        u = self.u
        for reg, value in ((R.UC_PPC_REG_1, 0x7000ff00), (R.UC_PPC_REG_23, 0),
                           (R.UC_PPC_REG_29, 0x60000200), (R.UC_PPC_REG_31, 0x60000000)):
            u.reg_write(reg, value)
        u.emu_start(0x8018c4b0, 0x8018c4f8, count=100000)
        if u.reg_read(R.UC_PPC_REG_PC)!=0x8018c4f8:
            raise ValueError('Original INIT loop budget')
        assert bytes(u.mem_read(0x60000010, 4)) == bytes(4)
        return bytes(u.mem_read(0x60006000, len(state)))

    def apply(self, state, script, time):
        self.prepare(state, script)
        for i in range(len(script['tracks'])):
            for reg, value in ((R.UC_PPC_REG_3, 0x60000000), (R.UC_PPC_REG_4, i),
                               (R.UC_PPC_REG_5, time&0xffffffff), (R.UC_PPC_REG_6, 0x60000100)):
                self.u.reg_write(reg, value)
            self.call(0x80182288)
        return bytes(self.u.mem_read(0x60006000, len(state)))


def verify(args):
    raw = args.dol.read_bytes()
    if hashlib.sha256(raw).hexdigest()!=DOL_SHA:
        raise ValueError('Wrong original executable')
    root = Path(__file__).resolve().parents[1]
    counts = dict(packages=0, initialized_objects=0, init_tracks=0, applied_scripts=0,
                  unsupported_scripts=0, callback_failures=0)
    with tempfile.TemporaryDirectory(prefix='mw-feng-state-') as tmp, DolphinFrsqrteReference(args.dolphin_reference) as oracle:
        library = Path(tmp)/'state.so'
        names = ['mw_feng_package.c', 'mw_feng_key.c', 'mw_feng_state.c']
        if args.native_math:
            names += ['mw_feng_math.c', 'mw_original_camera_placement.c', 'mw_gekko_math.c']
        sources = [str(root/'source_bmw'/name) for name in names]
        base = ['cc', '-std=c11', '-O2', '-fno-fast-math', '-ffp-contract=off', '-Wall', '-Wextra', '-Werror', '-pedantic', '-I'+str(root/'include')]
        subprocess.run(base+['-fPIC', '-shared', *sources, '-lm', '-o', str(library)], check=True)
        lib = C.CDLL(str(library)); configure(lib)
        lib.mw_feng_state_find_script.argtypes = [C.POINTER(Object), C.c_uint32, C.POINTER(Script)]
        lib.mw_feng_state_find_script.restype = C.c_int
        lib.mw_feng_state_static.argtypes = [C.POINTER(Object), C.c_void_p, C.c_size_t]
        lib.mw_feng_state_static.restype = C.c_int
        lib.mw_feng_state_initialize.argtypes = [C.POINTER(Object), C.POINTER(Math), C.c_void_p, C.c_size_t, C.POINTER(Scratch)]
        lib.mw_feng_state_initialize.restype = C.c_int
        lib.mw_feng_state_apply.argtypes = [C.POINTER(Object), C.POINTER(Script), C.c_int32, C.POINTER(Math), C.c_void_p, C.c_size_t, C.POINTER(Scratch)]
        lib.mw_feng_state_apply.restype = C.c_int
        ref = StateReference(raw, oracle)
        callback_errors = []
        def callback(address):
            @Scalar
            def invoke(x, out, unused):
                try:
                    out[0] = ref.scalar(address, x); return True
                except Exception as error:
                    callback_errors.append(str(error)); return False
            return invoke
        callbacks = [callback(address) for address in (0x80188b24, 0x80188b04, 0x80188aa4)]
        math = Math(*callbacks, None)
        if args.native_math:
            from build_feng_math import build_feng_math
            class MathPack(C.Structure):
                _fields_ = [('data', C.c_void_p), ('bytes', C.c_size_t)]
            converted = build_feng_math(raw)
            pack_bytes, pack = C.create_string_buffer(converted), MathPack()
            lib.mw_feng_math_open.argtypes = [C.POINTER(MathPack), C.c_void_p, C.c_size_t]
            lib.mw_feng_math_open.restype = C.c_bool
            lib.mw_feng_math_bind.argtypes = [C.POINTER(MathPack), C.POINTER(Math)]
            lib.mw_feng_math_bind.restype = C.c_bool
            assert lib.mw_feng_math_open(C.byref(pack), pack_bytes, len(converted))
            assert lib.mw_feng_math_bind(C.byref(pack), C.byref(math))
        seen = set(); paths = []
        for path in sorted(args.directory.glob('*.fng')):
            data = path.read_bytes(); digest = hashlib.sha256(data).hexdigest()
            if digest in seen:
                continue
            seen.add(digest); paths.append(path)
            expected = parse_package(data)
            buf, package = C.create_string_buffer(data), Package()
            assert lib.mw_feng_package_open(C.byref(package), buf, len(data))
            for i, obj in enumerate(expected['objects']):
                view = Object(); assert lib.mw_feng_object(C.byref(package), i, C.byref(view))
                native_static = bytes.fromhex(obj['static']['raw_hex'])
                output = C.create_string_buffer(b'\xa5'*(view.static_data.bytes+16))
                staging = C.create_string_buffer(view.static_data.bytes)
                capacity = max((len(t['keys']) for s in obj['scripts'] for t in s['tracks']), default=0)
                keys = C.create_string_buffer(max(20*capacity, 1))
                scratch = Scratch(C.addressof(staging), len(staging), C.addressof(keys), capacity)
                init = next(s for s in obj['scripts'] if s['id']==0x1744b3)
                original = ref.initialize(native_static, init)
                assert lib.mw_feng_state_initialize(C.byref(view), C.byref(math), output, view.static_data.bytes, C.byref(scratch))==1, (path, i)
                assert be_state(output.raw[:view.static_data.bytes]) == original, (path, i, 'INIT')
                assert output.raw[view.static_data.bytes:]==b'\xa5'*16+b'\0'
                counts['initialized_objects'] += 1
                counts['init_tracks'] += len(init['tracks'])
                # Check caller-selected non-INIT scripts at meaningful interior
                # and endpoint times, keeping the complete original byte state.
                if counts['applied_scripts']<args.script_cases:
                    for j, script_row in enumerate(obj['scripts']):
                        if script_row['id']==0x1744b3 or not script_row['tracks']:
                            continue
                        script = Script(); assert lib.mw_feng_object_script(C.byref(view), j, C.byref(script))
                        for time in (0, script.length_time_units//2, script.length_time_units):
                            before = bytes(output.raw)
                            original = ref.apply(before[:view.static_data.bytes], script_row, time)
                            status = lib.mw_feng_state_apply(C.byref(view), C.byref(script), time, C.byref(math), output, view.static_data.bytes, C.byref(scratch))
                            if status==-1:
                                assert output.raw==before
                                counts['unsupported_scripts'] += 1
                            else:
                                assert status==1, (path, i, j, time, status)
                                assert be_state(output.raw[:view.static_data.bytes])==original, (path, i, j, time)
                                counts['applied_scripts'] += 1
                        if counts['applied_scripts']>=args.script_cases:
                            break
            counts['packages'] += 1
        if callback_errors:
            raise AssertionError(callback_errors)
        counts['callback_failures'] = len(callback_errors)
        # Standalone native fault cases run with ASan/UBSan, avoiding ctypes
        # runtime interposition. It tests rollback after a prior field write.
        harness_source = Path(tmp)/'faults.c'
        harness_source.write_text(FAULT_HARNESS)
        harness = Path(tmp)/'faults'
        subprocess.run(base+['-fsanitize=address,undefined', '-fno-omit-frame-pointer', '-no-pie', *sources, str(harness_source), '-lm', '-o', str(harness)], check=True)
        subprocess.run([str(harness), *map(str, paths)], check=True)
    return {'schema': 1, 'source_dol_sha256': DOL_SHA, 'compared': counts,
            'bit_mismatches': 0, 'asan_ubsan_rollback': True,
            'native_math_providers': args.native_math,
            'scope': 'Original reader INIT numeric loop and FEKeyInterp field writes; not list-cell callbacks, script chains/events, complete object lifecycle or rendered menus'}


FAULT_HARNESS = r'''
#include "mw_feng_state.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned long initialized,rollback;
static void check(const char *path){
 FILE*f=fopen(path,"rb");assert(f);assert(!fseek(f,0,SEEK_END));long n=ftell(f);assert(n>0);rewind(f);size_t bytes=(size_t)n;
 unsigned char *data=malloc(bytes),*bad=malloc(bytes);assert(data&&bad);assert(fread(data,1,bytes,f)==bytes);assert(!fclose(f));
 MwFengPackage p;assert(mw_feng_package_open(&p,data,bytes));bool tested_rollback=false;
 for(uint32_t i=0;i<p.object_count;i++){
  MwFengObject o;assert(mw_feng_object(&p,i,&o));MwFengScriptView script;assert(mw_feng_state_find_script(&o,MW_FENG_INIT_SCRIPT_ID,&script)==1);
  size_t size,capacity;assert(mw_feng_state_requirements(&script,&size,&capacity));
  unsigned char output[4096+32],saved[4096+32],stage[4096];MwFengKey keys[256];assert(size<=4096&&capacity<=256);
  memset(output,0xa5,sizeof output);memcpy(saved,output,sizeof output);MwFengStateScratch scratch={stage,sizeof stage,keys,256};
  assert(mw_feng_state_initialize(&o,NULL,output+16,size,&scratch)==1);initialized++;
  for(unsigned j=0;j<16;j++)assert(output[j]==0xa5&&output[16+size+j]==0xa5);
  memcpy(saved,output,sizeof output);MwFengStateScratch short_scratch=scratch;short_scratch.staging_bytes=size-1;
  assert(mw_feng_state_initialize(&o,NULL,output+16,size,&short_scratch)==MW_FENG_STATE_SCRATCH_TOO_SMALL);assert(!memcmp(output,saved,sizeof output));
  short_scratch=scratch;short_scratch.staging=output+16;
  assert(mw_feng_state_initialize(&o,NULL,output+16,size,&short_scratch)==MW_FENG_STATE_INVALID);assert(!memcmp(output,saved,sizeof output));
  if(capacity){short_scratch=scratch;short_scratch.key_capacity=capacity-1;assert(mw_feng_state_initialize(&o,NULL,output+16,size,&short_scratch)==MW_FENG_STATE_SCRATCH_TOO_SMALL);assert(!memcmp(output,saved,sizeof output));}
  assert(mw_feng_state_initialize(&o,NULL,output+16,size-1,&scratch)==MW_FENG_STATE_INVALID);assert(!memcmp(output,saved,sizeof output));
  MwFengScriptView missing=script;assert(mw_feng_state_find_script(&o,0,&missing)==MW_FENG_STATE_MISSING_SCRIPT);assert(!memcmp(&script,&missing,sizeof script));
  if(script.track_count>=2&&!tested_rollback){
   memcpy(bad,data,bytes);unsigned field=0;
   for(size_t at=0;at<script.tags.bytes;){const unsigned char*t=script.tags.data+at;size_t count=t[2]|(size_t)t[3]<<8;
    if(t[0]=='F'&&t[1]=='I'&&++field==2){bad[(size_t)(t-data)+4]=0;break;}at+=4+count;
   }
   MwFengPackage changed;assert(mw_feng_package_open(&changed,bad,bytes));MwFengObject bad_object;assert(mw_feng_object(&changed,i,&bad_object));
   MwFengScriptView bad_script;assert(mw_feng_state_find_script(&bad_object,MW_FENG_INIT_SCRIPT_ID,&bad_script)==1);
   memset(output,0xa5,sizeof output);memcpy(saved,output,sizeof output);
   assert(mw_feng_state_apply(&bad_object,&bad_script,0,NULL,output+16,size,&scratch)==MW_FENG_STATE_UNSUPPORTED);assert(!memcmp(output,saved,sizeof output));
   assert(memcmp(stage,output+16,size)!=0);rollback++;tested_rollback=true;
   assert(mw_feng_state_initialize(&bad_object,NULL,output+16,size,&scratch)==MW_FENG_STATE_UNSUPPORTED);assert(!memcmp(output,saved,sizeof output));
  }
 }
 free(bad);free(data);
}
int main(int argc,char**argv){assert(argc>1);for(int i=1;i<argc;i++)check(argv[i]);assert(rollback);printf("FEng state sanitizer: %lu initialized objects, %lu failed-second-track rollbacks passed.\n",initialized,rollback);return 0;}
'''


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--dol', type=Path, required=True)
    p.add_argument('--directory', type=Path, required=True)
    p.add_argument('--dolphin-reference', type=Path, required=True)
    p.add_argument('--script-cases', type=int, default=300)
    p.add_argument('--native-math', action='store_true')
    p.add_argument('--output', type=Path)
    args = p.parse_args(); result = verify(args)
    if args.output:
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_text(json.dumps(result, indent=2)+'\n')
    print(json.dumps(result))


if __name__ == '__main__':
    main()
