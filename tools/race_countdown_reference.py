#!/usr/bin/env python3
"""Compare numeric countdown state/commands with unchanged original functions.

Actual frontend rendering, sound submission, messages and input controllers are
explicit captured call boundaries. Original executable bytes stay private.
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
from map_recovery_contact_reference import OriginalContactReference
from vehicle_ppc_reference import DOL_SHA256

ROOT = Path(__file__).resolve().parents[1]
class State(C.Structure):
    _fields_ = [('value', C.c_int32), ('second_tick', C.c_uint32)]
class Commands(C.Structure):
    _fields_ = [('animation',C.c_uint32),('number',C.c_int32)] + [(n,C.c_bool) for n in (
        'number_present','go_text','countdown_done','start_sound',
        'driver_controls_present','driver_controls_locked','input_lock_present','input_locked')]

class Original(OriginalContactReference):
    OWNER=0x60001000
    def __init__(self,raw):
        if hashlib.sha256(raw).hexdigest()!=DOL_SHA256:raise ValueError('Wrong executable')
        super().__init__(raw,None)
        self.extra_allowed=((0x80145f10,0x801463d4),)
        self.commands=Commands();self.control_calls=[];self.numbers=[];self.go_text=[]
    def _hook(self,u,pc,size,data):
        r=self.reg
        if pc in (0x80130d10,0x801323c8,0x800c9da0,0x8020bf34,0x801eb8d0,
                  0x801de56c,0x800a9f18,0x800a62c8,0x801325e8):
            a,b,c=(u.reg_read(r.UC_PPC_REG_3+i) for i in range(3))
            if pc==0x80130d10:self.commands.animation=b
            elif pc==0x801323c8:self.go_text.append((a,b));self.commands.go_text=True
            elif pc==0x800c9da0:u.mem_write(a,struct.pack('>I',0))
            elif pc==0x8020bf34:self.commands.countdown_done=True
            elif pc==0x801eb8d0:u.reg_write(r.UC_PPC_REG_3,0x60008000)
            elif pc==0x801de56c:
                self.control_calls.append(c)
                self.commands.driver_controls_present=True;self.commands.driver_controls_locked=bool(c)
            elif pc==0x800a9f18:self.commands.input_lock_present=True;self.commands.input_locked=bool(a)
            elif pc==0x800a62c8:self.commands.start_sound=True
            else:
                self.numbers.append((a,c));self.commands.number_present=True
                self.commands.number=C.c_int32(c).value
            u.reg_write(r.UC_PPC_REG_PC,u.reg_read(r.UC_PPC_REG_LR));return
        super()._hook(u,pc,size,data)
    def call(self,state,tick,frontend=True,entry=0x80145f10):
        u=self.u;r=self.reg;self.commands=Commands();self.control_calls=[];self.numbers=[];self.go_text=[]
        self.pair1={};self.instructions=0
        owner=bytearray(0x48)
        for off,value in ((0x30,0x60002000 if frontend else 0),(0x34,0x60003000),(0x38,0x60004000)):
            struct.pack_into('>I',owner,off,value)
        struct.pack_into('>iI',owner,0x3c,state.value,state.second_tick)
        u.mem_write(self.OWNER,bytes(owner));u.mem_write(0x804800c0,struct.pack('>I',tick))
        u.mem_write(0x7000f000,bytes(4096));u.reg_write(r.UC_PPC_REG_1,0x7000ff00)
        u.reg_write(r.UC_PPC_REG_3,self.OWNER);u.reg_write(r.UC_PPC_REG_LR,0x6000fff0)
        u.emu_start(entry,0x6000fff0,count=1000,timeout=200000)
        if u.reg_read(r.UC_PPC_REG_PC)!=0x6000fff0:raise ValueError('Budget exhausted')
        if self.control_calls and (len(self.control_calls)!=4 or len(set(self.control_calls))!=1):
            raise ValueError('Unexpected source driver-controller commands')
        if self.numbers and (len(self.numbers)!=2 or self.numbers[0][1]!=self.numbers[1][1]):
            raise ValueError('Unexpected source number/shadow commands')
        if self.go_text and [v[1] for v in self.go_text]!=[0x61223ab5,0x61223ab5]:
            raise ValueError('Unexpected source GO language keys')
        out=State(*struct.unpack('>iI',bytes(u.mem_read(self.OWNER+0x3c,8))))
        return out,self.commands,self.floating(1)

def verify(dol,output,cases):
    ref=Original(dol.read_bytes());rng=random.Random(0x145f10)
    with tempfile.TemporaryDirectory() as directory:
        so=Path(directory)/'countdown.so'
        subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-ffp-contract=off',
            '-shared','-fPIC','-I'+str(ROOT/'include'),str(ROOT/'source_bmw/mw_race_countdown.c'),
            '-o',str(so)],check=True)
        lib=C.CDLL(str(so))
        lib.mw_race_countdown_update.argtypes=[C.POINTER(State),C.c_uint32,C.c_bool,C.POINTER(Commands)]
        lib.mw_race_countdown_update.restype=C.c_bool
        lib.mw_race_countdown_seconds.argtypes=[C.POINTER(State),C.c_uint32,C.POINTER(C.c_float)]
        lib.mw_race_countdown_seconds.restype=C.c_bool
        lib.mw_race_countdown_begin.argtypes=[C.POINTER(State),C.POINTER(Commands)]
        lib.mw_race_countdown_begin.restype=C.c_bool
        branches={};ticks=[0,0x7fffffff,1,3999,4000,4001,23999,24000,24001,0xffffffff]
        for i in range(cases):
            value=rng.choice([-3,-1,0,1,2,3,4,5,99])
            base=rng.getrandbits(32)
            delta=rng.choice(ticks) if i%2 else rng.getrandbits(32)
            tick=(base+delta)&0xffffffff if i%3 else delta
            frontend=i%13!=0
            state=State(value,base);expected,commands,_=ref.call(state,tick,frontend)
            actual=State(value,base);got=Commands()
            assert lib.mw_race_countdown_update(C.byref(actual),tick,frontend,C.byref(got))
            if bytes(actual)!=bytes(expected) or bytes(got)!=bytes(commands):
                raise AssertionError((i,value,hex(base),hex(tick),frontend,
                    bytes(actual).hex(),bytes(expected).hex(),bytes(got).hex(),bytes(commands).hex()))
            _,_,seconds=ref.call(state,tick,frontend,0x8014633c)
            got_seconds=C.c_float()
            assert lib.mw_race_countdown_seconds(C.byref(state),tick,C.byref(got_seconds))
            assert struct.pack('>f',seconds)==struct.pack('>f',got_seconds.value),(i,seconds,got_seconds.value)
            branch=str(actual.value);branches[branch]=branches.get(branch,0)+1
        for value in (-1,0,1,2,3,4,99):
            state=State(value,123);expected,commands,_=ref.call(state,0,True,0x801462ec)
            got=Commands();assert lib.mw_race_countdown_begin(C.byref(state),C.byref(got))
            assert bytes(state)==bytes(expected) and bytes(got)==bytes(commands)
    result={'source_dol_sha256':DOL_SHA256,'original_Update_calls':cases,
        'original_GetSeconds_calls':cases,'original_Begin_calls':7,'mismatches':0,
        'result_counts':branches,'limits':['UI/sound/message/controller operations captured at actual external calls',
        'Caller must supply actual pause-aware 4000Hz source clock and frontend readiness',
        'No original executable bytes exported; this is not full original race-state progression']}
    output.parent.mkdir(parents=True,exist_ok=True);output.write_text(json.dumps(result,indent=2)+'\n')
    return result
if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--dol',type=Path,required=True);parser.add_argument('--output',type=Path,required=True)
    parser.add_argument('--cases',type=int,default=4096);args=parser.parse_args()
    print(json.dumps(verify(args.dol,args.output,args.cases),indent=2))
