#!/usr/bin/env python3
"""Original normal-shop performance quote, no-trade-in and checkout evidence.

Actual source pvehicle GetMaxLevel and FE row lookup are supplied typed source
boundaries. Original GetPartPrice/GetNumPackages/GetMaxPackages/price arithmetic,
CanTradeIn, CanCheckout, SpendCash and InstallPerfPkg execute unchanged.
"""
import argparse
import ctypes as C
import json
from pathlib import Path
import struct
import subprocess
import tempfile
from verify_shop_prices import Reference as PriceReference,Prices,ROOT

class Reference(PriceReference):
    MANAGER=0x60002000;DATABASE=0x60003000;PROFILE=0x60004000
    ITEM=0x60006000;CUSTOM=0x60007000;NODE=0x60006100
    def __init__(self,raw):
        super().__init__(raw)
        self.extra_allowed+=((0x803b0e94,0x803b0f68),(0x803b15a0,0x803b1614),
            (0x803b0598,0x803b0600),(0x803b0c24,0x803b0dc0),(0x803b1410,0x803b14f0),
            (0x8015fdf8,0x8015fe1c),(0x803b5ad8,0x803b5b58))
        self.maximum=0;self.total=0;self.checkout_mode=False
    def _hook(self,u,pc,size,user):
        r=self.reg
        def result(value):
            u.reg_write(r.UC_PPC_REG_3,value);u.reg_write(r.UC_PPC_REG_PC,u.reg_read(r.UC_PPC_REG_LR))
        if pc==0x801782b0:result(0);return
        if pc==0x80222f20:result(self.maximum);return
        if pc==0x803b1b08:result(2);return
        if pc==0x803b3500:result(1);return
        if pc==0x803b0abc:result(self.total);return
        if pc==0x80165c4c:result(0x60008000);return
        if pc==0x80165c28:result(self.CUSTOM);return
        if pc==0x8016673c:result(1);return
        if pc==0x803b13ac:result(0);return
        return super()._hook(u,pc,size,user)
    def call(self,at,r3,r4=0,stop=0x6000fff0):
        self.instructions=0;self.pair1={};u=self.u;r=self.reg
        for n,value in ((1,0x7000f000),(3,r3),(4,r4)):u.reg_write(r.UC_PPC_REG_0+n,value)
        u.reg_write(r.UC_PPC_REG_LR,0x6000fff0);u.emu_start(at,stop,count=100000,timeout=1000000)
        assert u.reg_read(r.UC_PPC_REG_PC)==stop
        return u.reg_read(r.UC_PPC_REG_3)
    def quote(self,kind,maximum,level,row):
        self.maximum=maximum;self.entity=kind+4;self.level=(4 if kind in (1,3,4) else 3)-maximum+level;self.record=row is not None
        if row:self.u.mem_write(0x60001000,row)
        item=bytearray(44);struct.pack_into('>III',item,0x10,level,kind,1);self.u.mem_write(self.ITEM,bytes(item))
        return self.call(0x803b0e94,self.MANAGER,self.ITEM)
    def no_trade(self):return self.call(0x803b0598,self.MANAGER,self.ITEM)==0
    def admit(self,cash,cost):
        self.total=cost;u=self.u
        u.mem_write(0x8041c484,struct.pack('>I',self.DATABASE));u.mem_write(self.DATABASE+0x20,struct.pack('>I',self.PROFILE));u.mem_write(self.PROFILE+0xf0,struct.pack('>I',cash))
        return bool(self.call(0x803b5ad8,0))
    def checkout(self,kind,level,cost,cash):
        u=self.u;self.admit(cash,cost)
        u.mem_write(self.MANAGER+4,struct.pack('>I',0x60002200));u.mem_write(0x60002200,bytes(32))
        sentinel=self.MANAGER+0x1b4;u.mem_write(sentinel,struct.pack('>I',self.NODE))
        node=bytearray(24);struct.pack_into('>IIIII',node,0,sentinel,sentinel,self.ITEM,0,1);u.mem_write(self.NODE,bytes(node))
        item=bytearray(44);struct.pack_into('>III',item,0x10,level,kind,1);struct.pack_into('>I',item,0x20,cost);u.mem_write(self.ITEM,bytes(item))
        u.mem_write(self.CUSTOM,bytes(0x138));self.call(0x803b0c24,self.MANAGER,stop=0x803b0dc0)
        return struct.unpack('>I',u.mem_read(self.PROFILE+0xf0,4))[0],struct.unpack('>7I',u.mem_read(self.CUSTOM+0x118,28))

def verify(a):
    nup=a.parts.read_bytes();npb=a.bank.read_bytes();nsp=a.prices.read_bytes();rows={}
    for i in range(struct.unpack_from('<I',nsp,16)[0]):
        entity,level,word4,cost=struct.unpack_from('<IIIf',nsp,128+i*16);rows[entity,level]=(word4,cost)
    maxima={}
    for i in range(struct.unpack_from('<I',nup,16)[0]):
        row=struct.unpack_from('<10I',nup,128+i*40);maxima[row[0],row[1]]=row[7]
    profiles=[struct.unpack_from('<I',npb,128+i*40)[0] for i in range(struct.unpack_from('<I',npb,16)[0])]
    with tempfile.TemporaryDirectory() as td:
        so=Path(td)/'prices.so';subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-shared','-fPIC','-I'+str(ROOT/'include'),str(ROOT/'source_bmw/mw_shop_prices.c'),'-lm','-o',str(so)],check=True)
        lib=C.CDLL(str(so));lib.mw_shop_prices_open.argtypes=[C.POINTER(Prices),C.c_void_p,C.c_size_t];lib.mw_shop_prices_open.restype=C.c_bool
        lib.mw_shop_performance_vehicle_price.argtypes=[C.POINTER(Prices),C.c_int32,C.c_int32,C.c_int32,C.POINTER(C.c_int32),C.POINTER(C.c_uint32)]
        data=C.create_string_buffer(nsp);pack=Prices();assert lib.mw_shop_prices_open(C.byref(pack),data,len(nsp))
        ref=Reference(a.dol.read_bytes());quotes=admissions=debits=0
        for key in profiles:
            for kind in range(7):
                maximum=maxima[key,kind]
                for level in range(1,maximum+1):
                    global_level=(4 if kind in (1,3,4) else 3)-maximum+level
                    word4,cost=rows[kind+4,global_level];source=struct.pack('>IIf',global_level,word4,cost)
                    expected=ref.quote(kind,maximum,level,source);native=C.c_uint32();mapped=C.c_int32()
                    assert lib.mw_shop_performance_vehicle_price(C.byref(pack),kind,maximum,level,C.byref(mapped),C.byref(native))==1
                    assert (native.value,mapped.value)==(expected,global_level);assert ref.no_trade();quotes+=1
                    for cash in sorted({0,max(expected-1,0),expected,expected+100,0x80000000}):
                        assert ref.admit(cash,expected)==(cash<=0x7fffffff and cash>=expected);admissions+=1
                    for cash in (expected,expected+100):
                        wallet,installed=ref.checkout(kind,level,expected,cash)
                        assert wallet==cash-expected and installed[kind]==level and sum(installed)==level;debits+=1
        return dict(original_normal_performance_quote_cases=quotes,original_no_performance_trade_in_cases=quotes,
                    original_affordability_cases=admissions,original_checkout_debit_install_cases=debits,mismatches=0,
                    limits=['Actual GetMaxLevel and FE row data are typed original input boundaries',
                            'Original checkout stops before cart teardown; physical WriteRecordIntoPhysics and preview are supplied success boundaries',
                            'No owned-level inventory/free reinstall, stock0 purchase, Junkman/backroom or performance trade-in is claimed'])
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for n in ('parts','bank','prices','dol','output'):p.add_argument('--'+n,type=Path,required=True)
    a=p.parse_args();r=verify(a);a.output.write_text(json.dumps(r,indent=2)+'\n');print(json.dumps(r))
