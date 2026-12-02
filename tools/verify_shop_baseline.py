#!/usr/bin/env python3
"""Compare baseline dispatch and ClearAllNewStatus with original instructions.

Typed attribute arrays, event allocation and EAwardUpgrade dispatch are explicit
boundaries. Original baseline getters, dispatch order and clear-bank code run.
No car/part unlock effects or live career admission are claimed.
"""
import argparse
import ctypes as C
import hashlib
import json
from pathlib import Path
import random
import struct
import subprocess
import tempfile
import zlib
from verify_shop_prices import Reference as PricesReference,UnlockBank

ROOT=Path(__file__).resolve().parents[1]
class Pack(C.Structure):_fields_=[('data',C.c_void_p),('bytes',C.c_size_t)]
class Command(C.Structure):_fields_=[('kind',C.c_uint32),('key',C.c_uint32)]
class Awards(C.Structure):_fields_=[('data',C.c_void_p),('bytes',C.c_size_t),('count',C.c_uint32)]
class Award(C.Structure):_fields_=[('key',C.c_uint32),('level',C.c_int32),('type',C.c_char_p)]
class Reference(PricesReference):
    def __init__(self,raw):
        super().__init__(raw)
        self.extra_allowed+=((0x801d7d0c,0x801d7d54),(0x801a97c0,0x801a9854),
                             (0x8017c624,0x8017c670),(0x8017b644,0x8017b688))
    def _hook(self,u,pc,size,user):
        if self.awarding:return super()._hook(u,pc,size,user)
        r=self.reg
        def result(value=None):
            if value is not None:u.reg_write(r.UC_PPC_REG_3,value)
            u.reg_write(r.UC_PPC_REG_PC,u.reg_read(r.UC_PPC_REG_LR))
        if pc==0x80056c20:
            assert u.reg_read(r.UC_PPC_REG_4)==0x60005000 and u.reg_read(r.UC_PPC_REG_5)==0xbaf89280
            result();return
        if pc==0x8005865c:result(len(self.keys));return
        if pc==0x800584c8:
            assert u.reg_read(r.UC_PPC_REG_4)==2;result();return
        if pc==0x80057250:
            assert u.reg_read(r.UC_PPC_REG_3)==0x60005000 and u.reg_read(r.UC_PPC_REG_4)==0xbaf89280
            i=u.reg_read(r.UC_PPC_REG_5);assert i<len(self.keys)
            u.mem_write(0x60001000,struct.pack('>I',self.keys[i]));result(0x60001000);return
        if pc==0x801eb8d0:
            assert u.reg_read(r.UC_PPC_REG_3)==12;result(0x60008000);return
        if pc==0x801d497c:
            assert u.reg_read(r.UC_PPC_REG_3)==0x60008000
            self.commands.append((2,u.reg_read(r.UC_PPC_REG_4)));result(0x60008000);return
        if pc==0x8017c624:self.commands.append((1,0))
        return super()._hook(u,pc,size,user)
    def fragment(self,keys,initial):
        self.keys=keys;self.commands=[];self.instructions=0;self.pair1={};u=self.u;r=self.reg
        u.mem_write(0x80473ac4,initial[:456]);u.mem_write(0x80473c8c,initial[456:])
        for n,v in [(1,0x7000f000),(30,0x60005000),(31,15)]:u.reg_write(r.UC_PPC_REG_0+n,v)
        u.emu_start(0x801d7d0c,0x801d7d54,count=100000,timeout=1000000)
        assert u.reg_read(r.UC_PPC_REG_PC)==0x801d7d54
        return self.commands,bytes(u.mem_read(0x80473ac4,456))+bytes(u.mem_read(0x80473c8c,57))

def packet(keys):
    b=bytearray(320)
    struct.pack_into('<4s7I',b,0,b'NSB1',1,320+4*len(keys),0,16,128,12,len(keys))
    for i in range(16):struct.pack_into('<3I',b,128+i*12,i+1,320 if i==0 else 320+4*len(keys),len(keys) if i==0 else 0)
    for key in keys:b.extend(struct.pack('<I',key))
    struct.pack_into('<I',b,12,zlib.crc32(b[16:]));return b

def verify(a):
    data=a.packet.read_bytes();manifest=json.loads((a.packet.parent/'manifest.json').read_text())
    if hashlib.sha256(data).hexdigest()!=manifest['sha256']:raise ValueError('Private packet changed')
    with tempfile.TemporaryDirectory() as td:
        so=Path(td)/'baseline.so'
        subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-shared','-fPIC','-I'+str(ROOT/'include'),
            str(ROOT/'source_bmw/mw_shop_baseline.c'),str(ROOT/'source_bmw/mw_shop_prices.c'),
            str(ROOT/'source_bmw/mw_shop_awards.c'),'-lm','-o',str(so)],check=True)
        lib=C.CDLL(str(so));lib.mw_shop_baseline_open.argtypes=[C.POINTER(Pack),C.c_void_p,C.c_size_t];lib.mw_shop_baseline_open.restype=C.c_bool
        lib.mw_shop_baseline_plan.argtypes=[C.POINTER(Pack),C.c_uint32,C.POINTER(Command),C.c_size_t,C.POINTER(C.c_size_t)];lib.mw_shop_baseline_plan.restype=C.c_bool
        lib.mw_shop_unlock_clear_new.argtypes=[C.POINTER(UnlockBank)];lib.mw_shop_unlock_clear_new.restype=C.c_bool
        raw=C.create_string_buffer(data);view=Pack();assert lib.mw_shop_baseline_open(C.byref(view),raw,len(data))
        award_rows={};award_bank_cases=0
        if a.awards:
            award_data=a.awards.read_bytes();award_manifest=json.loads((a.awards.parent/'manifest.json').read_text())
            assert hashlib.sha256(award_data).hexdigest()==award_manifest['sha256']
            award_raw=C.create_string_buffer(award_data);awards=Awards()
            lib.mw_shop_awards_open.argtypes=[C.POINTER(Awards),C.c_void_p,C.c_size_t];lib.mw_shop_awards_open.restype=C.c_bool
            lib.mw_shop_awards_find.argtypes=[C.POINTER(Awards),C.c_uint32,C.POINTER(Award)];lib.mw_shop_awards_find.restype=C.c_bool
            lib.mw_shop_baseline_apply_parts.argtypes=[C.POINTER(Pack),C.POINTER(Awards),C.c_uint32,C.POINTER(UnlockBank),C.POINTER(UnlockBank)]
            lib.mw_shop_baseline_apply_parts.restype=C.c_bool
            assert lib.mw_shop_awards_open(C.byref(awards),award_raw,len(award_data))
            for record in award_manifest['provenance']:
                key=int(record['key'],16);award=Award();assert lib.mw_shop_awards_find(C.byref(awards),key,C.byref(award))
                assert (award.type.decode(),award.level)==(record['type'],record['level'])
                award_rows[key]=record
        ref=Reference(a.dol.read_bytes());rng=random.Random(0x801d7d0c);cases=0
        inputs=[(view,x['bin'],[int(k,16) for k in x['ordered_keys']]) for x in manifest['provenance']]
        for i in range(256):
            keys=[0 if rng.randrange(4)==0 else rng.getrandbits(32) for _ in range(i%65)]
            synthetic=packet(keys);buf=C.create_string_buffer(bytes(synthetic));p=Pack();assert lib.mw_shop_baseline_open(C.byref(p),buf,len(synthetic))
            # Keep each borrowed backing allocation alive until used below.
            inputs.append((p,1,keys,buf))
        for entry in inputs:
            p,bin,keys=entry[:3];initial=rng.randbytes(513);bank=UnlockBank();C.memmove(C.byref(bank),initial,513);bank.initialized=True
            expected_commands,expected_bank=ref.fragment(keys,initial)
            commands=(Command*65)();count=C.c_size_t(999)
            assert lib.mw_shop_baseline_plan(C.byref(p),bin,commands,65,C.byref(count))
            assert [(commands[i].kind,commands[i].key) for i in range(count.value)]==expected_commands
            assert lib.mw_shop_unlock_clear_new(C.byref(bank)) and bytes(bank)[:513]==expected_bank
            if a.awards and len(entry)==3:
                # The original fragment just cleared the bank. Execute the
                # unchanged part consumer for each original typed record.
                for key in keys:
                    if key:
                        record=award_rows[key];expected_bank=ref.award(record['type'],record['level'])
                before=UnlockBank();C.memmove(C.byref(before),initial,513);before.initialized=True
                after=UnlockBank();assert lib.mw_shop_baseline_apply_parts(C.byref(view),C.byref(awards),bin,C.byref(before),C.byref(after))
                assert bytes(after)[:513]==expected_bank
                award_bank_cases+=1
            cases+=1
        if a.awards:
            # Check cumulative progression as well as independent random banks.
            current=ref.bank();native=UnlockBank();C.memmove(C.byref(native),current,513);native.initialized=True
            by_bin={x['bin']:[int(k,16) for k in x['ordered_keys']] for x in manifest['provenance']}
            for bin in range(16,0,-1):
                keys=by_bin[bin];_,current=ref.fragment(keys,current)
                for key in keys:
                    if key:
                        record=award_rows[key];current=ref.award(record['type'],record['level'])
                assert lib.mw_shop_baseline_apply_parts(C.byref(view),C.byref(awards),bin,C.byref(native),C.byref(native))
                assert bytes(native)[:513]==current
                award_bank_cases+=1
        return dict(original_dispatch_and_full_bank_cases=cases,original_baseline_award_bank_cases=award_bank_cases,
            original_part_records=len(award_rows),source_bins=16,source_keys=manifest['keys'],mismatches=0,
            limits=['Typed attribute array ownership supplied; original getters/branch/loop/clear code unchanged',
                    'General EAwardUpgrade car branch remains separate; optional verified baseline part rows use original AwardUnlockUpgrade',
                    'No live bin admission, NPS persistence, shop purchase/install or vehicle compatibility claim'])
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for n in ('packet','dol','output'):p.add_argument('--'+n,type=Path,required=True)
    p.add_argument('--awards',type=Path,help='Optional source-classified baseline part award packet')
    a=p.parse_args();r=verify(a);a.output.write_text(json.dumps(r,indent=2)+'\n');print(json.dumps(r))
