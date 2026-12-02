#!/usr/bin/env python3
"""Compare NSP1 prices with unchanged original performance price consumer.

GetUnlockableInfo's collection lookup is an explicit supplied FE row boundary;
mapping, branch, float load and fctiwz execute original instructions. Native
quotes are also checked against every source-provenanced FECarPartInfo record.
"""
import argparse
import ctypes as C
import hashlib
import json
import struct
import subprocess
import tempfile
from pathlib import Path
from map_recovery_contact_reference import OriginalContactReference
from vehicle_ppc_reference import DOL_SHA256

ROOT=Path(__file__).resolve().parents[1]
class Prices(C.Structure):
    _fields_=[('data',C.c_void_p),('bytes',C.c_size_t),('count',C.c_uint32)]
class UnlockState(C.Structure):
    _fields_=[('level',C.c_int8),('maximum',C.c_uint8),('global_bypass',C.c_bool),('profile_bit14',C.c_bool),('profile_9118',C.c_bool)]
class UnlockBank(C.Structure):
    _fields_=[('records',(C.c_uint8*8)*57),('maximum',C.c_uint8*57),('initialized',C.c_bool)]
class Reference(OriginalContactReference):
    def __init__(self,raw):
        if hashlib.sha256(raw).hexdigest()!=DOL_SHA256:raise ValueError('Unexpected original DOL')
        super().__init__(raw,None);self.extra_allowed+=((0x8017ba68,0x8017bad4),(0x8017b7d4,0x8017b850),(0x8017a6b8,0x8017a834),(0x80179724,0x8017982c))
        self.extra_allowed+=((0x8017c4c0,0x8017c624),(0x80063034,0x80063098))
        self.awarding=False
    def _hook(self,u,pc,size,user):
        if self.awarding and pc==0x80057250:
            key=u.reg_read(self.reg.UC_PPC_REG_4)
            addresses={0xc385f75d:0x60001400,0x3c2fdaab:0x60001000,0xd267facc:0x60001100}
            if key not in addresses:raise ValueError('Unexpected original award field')
            u.reg_write(self.reg.UC_PPC_REG_3,addresses[key])
            u.reg_write(self.reg.UC_PPC_REG_PC,u.reg_read(self.reg.UC_PPC_REG_LR));return
        if pc==0x8005e168:
            r=self.reg;at=u.reg_read(r.UC_PPC_REG_3);value=u.reg_read(r.UC_PPC_REG_4);size=u.reg_read(r.UC_PPC_REG_5)
            assert (at,size)in((0x80473ac4,456),(0x80473c8c,57))and value==0
            u.mem_write(at,bytes(size));u.reg_write(r.UC_PPC_REG_PC,u.reg_read(r.UC_PPC_REG_LR));return
        if pc==0x8017b850:
            assert u.reg_read(self.reg.UC_PPC_REG_3)==self.entity
            assert u.reg_read(self.reg.UC_PPC_REG_4)==self.level&0xffffffff
            u.reg_write(self.reg.UC_PPC_REG_3,0x60001000 if self.record else 0)
            u.reg_write(self.reg.UC_PPC_REG_PC,u.reg_read(self.reg.UC_PPC_REG_LR));return
        return super()._hook(u,pc,size,user)
    def price(self,kind,level,record):
        self.instructions=0;self.pair1={};self.entity=kind+4;self.level=level;self.record=record
        u=self.u;r=self.reg
        if record:u.mem_write(0x60001000,record)
        for n,v in [(1,0x7000f000),(3,2),(4,kind&0xffffffff),(5,level&0xffffffff),(6,0)]:u.reg_write(r.UC_PPC_REG_0+n,v)
        u.reg_write(r.UC_PPC_REG_LR,0x6000fff0);u.emu_start(0x8017ba68,0x6000fff0,count=1000,timeout=1000000)
        assert u.reg_read(r.UC_PPC_REG_PC)==0x6000fff0
        return u.reg_read(r.UC_PPC_REG_3)
    def unlocked(self,state,level,backroom):
        self.instructions=0;self.pair1={};u=self.u;r=self.reg
        u.mem_write(0x8041eeb0,struct.pack('>I',state.global_bypass))
        u.mem_write(0x8041c484,struct.pack('>I',0x60002000));u.mem_write(0x60002020,struct.pack('>I',0x60003000))
        u.mem_write(0x600030e8,struct.pack('>I',0x4000 if state.profile_bit14 else 0))
        u.mem_write(0x6000c118,struct.pack('>I',state.profile_9118))
        u.mem_write(0x80473ac4+8*4,bytes([state.level&255]));u.mem_write(0x80473c8c+4,bytes([state.maximum]))
        for n,v in [(3,0),(4,4),(5,level&0xffffffff),(6,int(backroom))]:u.reg_write(r.UC_PPC_REG_0+n,v)
        u.reg_write(r.UC_PPC_REG_LR,0x6000fff0);u.emu_start(0x8017a6b8,0x6000fff0,count=1000,timeout=1000000)
        assert u.reg_read(r.UC_PPC_REG_PC)==0x6000fff0
        return bool(u.reg_read(r.UC_PPC_REG_3))
    def bank(self,entity=None,filters=0,level=0):
        self.instructions=0;self.pair1={};u=self.u;r=self.reg
        for n,v in [(1,0x7000f000),(3,entity or 0),(4,filters),(5,level&0xffffffff),(6,0)]:u.reg_write(r.UC_PPC_REG_0+n,v)
        u.reg_write(r.UC_PPC_REG_LR,0x6000fff0)
        u.emu_start(0x80179724 if entity is None else 0x801797c4,0x6000fff0,count=1000,timeout=1000000)
        assert u.reg_read(r.UC_PPC_REG_PC)==0x6000fff0
        return bytes(u.mem_read(0x80473ac4,456))+bytes(u.mem_read(0x80473c8c,57))
    def award(self,name,level):
        self.instructions=0;self.pair1={};u=self.u;r=self.reg
        u.mem_write(0x60001000,struct.pack('>I',0x60001200));u.mem_write(0x60001100,struct.pack('>I',level&0xffffffff))
        u.mem_write(0x60001200,name.encode()+b'\0');u.mem_write(0x60001400,bytes(4))
        for n,v in [(1,0x7000f000),(3,0x60005000)]:u.reg_write(r.UC_PPC_REG_0+n,v)
        u.reg_write(r.UC_PPC_REG_LR,0x6000fff0);self.awarding=True
        try:u.emu_start(0x8017c528,0x6000fff0,count=10000,timeout=1000000)
        finally:self.awarding=False
        assert u.reg_read(r.UC_PPC_REG_PC)==0x6000fff0
        return bytes(u.mem_read(0x80473ac4,456))+bytes(u.mem_read(0x80473c8c,57))
def verify(a):
    manifest=json.loads((a.packet.parent/'manifest.json').read_text());data=a.packet.read_bytes()
    if hashlib.sha256(data).hexdigest()!=manifest['sha256']:raise ValueError('Private packet hash differs')
    source={}
    for category in manifest['provenance']:
        for row in category['records']:
            source[category['entity'],row['level']]=row
    with tempfile.TemporaryDirectory() as td:
        so=Path(td)/'prices.so'
        subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-shared','-fPIC','-I'+str(ROOT/'include'),str(ROOT/'source_bmw/mw_shop_prices.c'),'-lm','-o',str(so)],check=True)
        lib=C.CDLL(str(so));lib.mw_shop_prices_open.argtypes=[C.POINTER(Prices),C.c_void_p,C.c_size_t];lib.mw_shop_prices_open.restype=C.c_bool
        lib.mw_shop_price.argtypes=[C.POINTER(Prices),C.c_uint32,C.c_int32,C.POINTER(C.c_uint32)]
        lib.mw_shop_performance_price.argtypes=[C.POINTER(Prices),C.c_int32,C.c_int32,C.POINTER(C.c_uint32)]
        raw=C.create_string_buffer(data);view=Prices();assert lib.mw_shop_prices_open(C.byref(view),raw,len(data))
        rows=0
        for (entity,level),row in source.items():
            cost=C.c_uint32();assert lib.mw_shop_price(C.byref(view),entity,level,C.byref(cost))==1 and cost.value==row['cost'];rows+=1
        ref=Reference(a.dol.read_bytes());cases=0
        for kind in range(-1,8):
            for level in range(-1,10):
                row=source.get((kind+4,level)) if 0<=kind<=6 else None
                original=None if row is None else struct.pack('>IIf',level,row['source_word_4'],row['source_cost'])
                expected=ref.price(kind,level,original);cost=C.c_uint32(0xdeadbeef)
                assert lib.mw_shop_performance_price(C.byref(view),kind,level,C.byref(cost))>=0 and cost.value==expected,(kind,level,cost.value,expected)
                cases+=1
        lib.mw_shop_career_level_unlocked.argtypes=[C.POINTER(UnlockState),C.c_int32,C.c_bool,C.POINTER(C.c_bool)]
        lib.mw_shop_career_level_unlocked.restype=C.c_bool;unlock_cases=0
        for current in (-128,-1,0,1,3,7,127):
            for maximum in (0,1,3,7,255):
                for flags in range(8):
                    state=UnlockState(current,maximum,bool(flags&1),bool(flags&2),bool(flags&4))
                    for level in (-1,0,1,2,3,4,7,8,128):
                        for backroom in (False,True):
                            result=C.c_bool();assert lib.mw_shop_career_level_unlocked(C.byref(state),level,backroom,C.byref(result))
                            assert result.value==ref.unlocked(state,level,backroom),(current,maximum,flags,level,backroom)
                            unlock_cases+=1
        lib.mw_shop_unlock_default.argtypes=[C.POINTER(UnlockBank)]
        lib.mw_shop_unlock_apply.argtypes=[C.POINTER(UnlockBank),C.c_uint32,C.c_uint32,C.c_int32];lib.mw_shop_unlock_apply.restype=C.c_bool
        bank=UnlockBank();lib.mw_shop_unlock_default(C.byref(bank));assert bytes(bank)[:513]==ref.bank();bank_cases=1
        for entity in range(57):
            for flags in range(8):
                for level in (-128,-1,0,1,7,128,255,256,1000):
                    assert lib.mw_shop_unlock_apply(C.byref(bank),entity,flags,level)
                    assert bytes(bank)[:513]==ref.bank(entity,flags,level),(entity,flags,level)
                    bank_cases+=1
        lib.mw_shop_award_upgrade.argtypes=[C.POINTER(UnlockBank),C.c_char_p,C.c_int32,C.POINTER(C.c_bool)]
        lib.mw_shop_award_upgrade.restype=C.c_bool;award_cases=0
        names=['brakes','chassis','engine','induction','nos','tires','transmission','bodykit','decals',
               'hood','hud','numbers','paint','rims','roofscoop','spoiler','tint','vinyls','Engine','']
        for name in names:
            for level in (-1,0,1,2,3,7,256):
                applied=C.c_bool();assert lib.mw_shop_award_upgrade(C.byref(bank),name.encode(),level,C.byref(applied))
                assert bytes(bank)[:513]==ref.award(name,level),(name,level)
                award_cases+=1
        return dict(source_rows=rows,original_performance_price_cases=cases,original_career_unlock_cases=unlock_cases,original_unlock_bank_cases=bank_cases,original_award_upgrade_cases=award_cases,mismatches=0,
                    limits=['Original collection lookup is an explicit source-provenanced record boundary',
                            'Default bank reset calls use external memset ownership boundary; original assignment/apply code unchanged',
                            'No live unlock command delivery/persistence, compatibility, purchase, installed performance or shop UI claim'])
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for n in ('packet','dol','output'):p.add_argument('--'+n,type=Path,required=True)
    a=p.parse_args();report=verify(a);a.output.write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
