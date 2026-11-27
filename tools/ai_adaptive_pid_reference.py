#!/usr/bin/env python3
"""Unchanged original adaptive PID constructor/update/output continuation checks."""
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
ROOT=Path(__file__).resolve().parents[1]
class Window(C.Structure):
    _fields_=[('values',C.c_float*64),('times',C.c_float*64),('total',C.c_float),('average',C.c_float),('window',C.c_float),('capacity',C.c_uint32),('count',C.c_uint32),('cursor',C.c_uint32),('oldest',C.c_uint32)]
class Parameters(C.Structure):
    _fields_=[('term_clamp',(C.c_float*2)*3),('adaptation_rule',C.c_uint32),('time_slice',C.c_float),('coefficient_clamp',(C.c_float*2)*3),('threshold',C.c_float*3),('gain',C.c_float*3),('alpha',C.c_float)]
class State(C.Structure):
    _fields_=[('parameters',Parameters),('coefficient',C.c_float*3),('model_error',C.c_float),('coefficient_derivative',Window*3),('model_error_derivative',Window),('terms',C.c_float*3)]
def fbits(v):return struct.pack('>f',v)
class Original(OriginalContactReference):
    OWNER=0x60001000
    def __init__(self,raw):
        if hashlib.sha256(raw).hexdigest()!=DOL_SHA256:raise ValueError('Wrong executable')
        super().__init__(raw,None)
        self.extra_allowed=((0x8002a1fc,0x8002aa88),(0x80044d68,0x80044d78),
            (0x80209190,0x80209714),(0x8020982c,0x802099cc),
            (0x8031c1c4,0x8031c3f0),(0x8031d704,0x8031d7fc),(0x8031dbac,0x8031dbd0))
        self.heap=0x60010000
        self.u.reg_write(self.reg.UC_PPC_REG_13,0x80506dc0)
        self.u.reg_write(self.reg.UC_PPC_REG_2,0x80516dc0)
    def _hook(self,u,pc,size,data):
        r=self.reg
        if pc==0x80192a0c:
            n=u.reg_read(r.UC_PPC_REG_4)
            if n>4096 or self.heap+n>=0x6002f000:raise ValueError('Unexpected allocation')
            at=self.heap;self.heap=(at+n+15)&~15;u.mem_write(at,bytes(n));u.reg_write(r.UC_PPC_REG_3,at)
            u.reg_write(r.UC_PPC_REG_PC,u.reg_read(r.UC_PPC_REG_LR));return
        if pc==0x8005e168:
            at,byte,n=(u.reg_read(r.UC_PPC_REG_3+i) for i in range(3))
            if not 0x60001000<=at<at+n<=0x60030000:raise ValueError('Unexpected initialization write')
            u.mem_write(at,bytes([byte&255])*n)
            u.reg_write(r.UC_PPC_REG_PC,u.reg_read(r.UC_PPC_REG_LR));return
        return super()._hook(u,pc,size,data)
    def call(self,entry,values=(),r4=0):
        r=self.reg;u=self.u;self.pair1={};self.instructions=0
        u.mem_write(0x7000f000,bytes(4096));u.reg_write(r.UC_PPC_REG_1,0x7000ff00)
        u.reg_write(r.UC_PPC_REG_3,self.OWNER);u.reg_write(r.UC_PPC_REG_4,r4)
        u.reg_write(r.UC_PPC_REG_LR,0x6000fff0)
        for i,v in enumerate(values):self.putfloating(i+1,v)
        u.emu_start(entry,0x6000fff0,count=100000,timeout=300000)
        if u.reg_read(r.UC_PPC_REG_PC)!=0x6000fff0:raise ValueError('Original PID budget exhausted')
        return self.floating(1)
    def construct(self,rule,window):
        self.heap=0x60010000;self.u.mem_write(self.OWNER,bytes(184))
        self.call(0x8002a9fc,[window],rule)
    def config(self,state):
        p=state.parameters;raw=bytearray(96)
        struct.pack_into('>6fIf6f3f3ff3f',raw,0,*[x for pair in p.term_clamp for x in pair],p.adaptation_rule,p.time_slice,
            *[x for pair in p.coefficient_clamp for x in pair],*p.threshold,*p.gain,p.alpha,*state.coefficient)
        return bytes(raw)
    def write_config(self,state):
        self.u.mem_write(self.OWNER,self.config(state));self.u.mem_write(self.OWNER+172,struct.pack('>3f',*state.terms))
    def window(self,at):
        raw=bytes(self.u.mem_read(at,56));capacity=raw[1];count=raw[2];cursor=raw[3]
        total,average=struct.unpack_from('>2f',raw,8);values=struct.unpack_from('>I',raw,16)[0]
        seconds,oldest,times=struct.unpack_from('>fII',raw,40)
        return dict(capacity=capacity,count=count,cursor=cursor,total=total,average=average,window=seconds,oldest=oldest,
            values=struct.unpack('>'+str(capacity)+'f',bytes(self.u.mem_read(values,capacity*4))),
            times=struct.unpack('>'+str(capacity)+'f',bytes(self.u.mem_read(times,capacity*4))))
    def compare(self,state,case):
        raw=bytes(self.u.mem_read(self.OWNER,184))
        if raw[:96]!=self.config(state):raise AssertionError((case,'parameters',raw[:96].hex(),self.config(state).hex()))
        for off,actual,name in ((84,state.coefficient,'coefficient'),(108,[state.model_error],'model_error'),(172,state.terms,'terms')):
            want=raw[off:off+len(actual)*4];got=b''.join(fbits(v) for v in actual)
            if want!=got:raise AssertionError((case,name,want.hex(),got.hex()))
        windows=[self.window(struct.unpack_from('>I',raw,96+i*4)[0]) for i in range(3)]+[self.window(self.OWNER+112)]
        for i,(want,actual) in enumerate(zip(windows,[*state.coefficient_derivative,state.model_error_derivative])):
            for name in ('capacity','count','cursor','oldest'):
                if want[name]!=getattr(actual,name):raise AssertionError((case,i,name,want[name],getattr(actual,name)))
            for name in ('total','average','window','values','times'):
                a=want[name] if name in ('values','times') else [want[name]]
                b=list(getattr(actual,name))[:actual.capacity] if name in ('values','times') else [getattr(actual,name)]
                if b''.join(fbits(v) for v in a)!=b''.join(fbits(v) for v in b):raise AssertionError((case,i,name,a,b))
    def update(self,state,setpoint,measurement,seconds,external,tick):
        self.write_config(state);self.u.mem_write(0x804800c0,struct.pack('>i',tick))
        self.call(0x8002aa5c,[setpoint,measurement,seconds,external])

def verify(dol,output,cases):
    ref=Original(dol.read_bytes());rng=random.Random(0x2a3fc);constructors=0;updates=0
    with tempfile.TemporaryDirectory() as td:
        so=Path(td)/'pid.so';subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-ffp-contract=off',
            '-shared','-fPIC','-I'+str(ROOT/'include'),str(ROOT/'source_bmw/mw_ai_adaptive_pid.c'),'-lm','-o',str(so)],check=True)
        lib=C.CDLL(str(so));lib.mw_ai_pid_construct.argtypes=[C.POINTER(State),C.c_uint32,C.c_float];lib.mw_ai_pid_construct.restype=C.c_bool
        lib.mw_ai_pid_update.argtypes=[C.POINTER(State),*[C.c_float]*4,C.c_int32];lib.mw_ai_pid_update.restype=C.c_bool
        lib.mw_ai_pid_output.argtypes=[C.POINTER(State),C.POINTER(C.c_float)];lib.mw_ai_pid_output.restype=C.c_bool
        lib.mw_ai_source_asin.argtypes=[C.c_float,C.POINTER(C.c_float)];lib.mw_ai_source_asin.restype=C.c_bool
        for rule in (0,1,2,3,4,5,99):
            for window in (.1,.2,.5,1):
                state=State();assert lib.mw_ai_pid_construct(C.byref(state),rule,window)
                ref.construct(rule,C.c_float(window).value);ref.compare(state,('ctor',rule,window));constructors+=1
        for trajectory in range(7):
            rule=trajectory if trajectory<6 else 99;window=rng.choice([.1,.2,.5,1]);state=State()
            assert lib.mw_ai_pid_construct(C.byref(state),rule,window);ref.construct(rule,C.c_float(window).value)
            tick=rng.randint(1,1000)
            for step in range((cases+6)//7):
                if updates>=cases:break
                tick+=rng.choice([16,67,133,400,800]);p=state.parameters
                p.time_slice=rng.choice([.1,.2,.5]);p.alpha=rng.choice([.01,.1,1,2])
                for i in range(3):
                    p.threshold[i]=rng.choice([0,.01,.5,100]);p.gain[i]=rng.choice([1e-5,5e-5,.001,.1])
                    p.coefficient_clamp[i][:]=rng.choice([(0,1),(-1,2),(.01,.1)])
                    p.term_clamp[i][:]=rng.choice([(-99999,99999),(-.5,.5),(-10,10)])
                    state.terms[i]=rng.uniform(-20,20)
                setpoint=C.c_float(rng.uniform(-10,10)).value;measurement=C.c_float(rng.uniform(-10,10)).value
                seconds=C.c_float(rng.choice([0,.0001,.001,1/60,.1])).value;external=C.c_float(rng.choice([-99999,-1,0,1])).value
                ref.update(state,setpoint,measurement,seconds,external,tick)
                if not lib.mw_ai_pid_update(C.byref(state),setpoint,measurement,seconds,external,tick):raise AssertionError(('native rejected',updates,rule,window,tick))
                ref.compare(state,updates);expected=ref.call(0x8002a5ec);actual=C.c_float()
                assert lib.mw_ai_pid_output(C.byref(state),C.byref(actual))
                if fbits(expected)!=fbits(actual.value):raise AssertionError((updates,'output',expected,actual.value))
                updates+=1
        edges=[0,0x80000000,0x31ffffff,0x32000000,0x3effffff,0x3f000000,0x3f799999,0x3f79999a,0x3f7fffff,0x3f800000]
        arguments=[struct.unpack('>f',struct.pack('>I',x|sign))[0] for x in edges for sign in (0,0x80000000)]
        arguments += [C.c_float(rng.uniform(-1,1)).value for _ in range(cases)]
        for i,x in enumerate(arguments):
            expected=ref.call(0x8031c1c4,[x]);actual=C.c_float()
            assert lib.mw_ai_source_asin(x,C.byref(actual))
            if fbits(expected)!=fbits(actual.value):raise AssertionError(('asin',i,x,expected,actual.value,fbits(expected).hex(),fbits(actual.value).hex()))
    result={'source_dol_sha256':DOL_SHA256,'unchanged_complete_Complicated_constructors':constructors,
        'unchanged_complete_Update_calls':updates,'unchanged_complete_GetOutput_calls':updates,'mismatches':0,
        'unchanged_complete_asinf_calls':len(arguments),'rules':[0,1,2,3,4,5,99],'limits':['Actual terms/tuning/clock providers are explicit; not complete original AI',
        'Allocator and memset operations are supplied memory boundaries; actual history arithmetic executes unchanged',
        'Native history bound64 slots; original AIVehiclePid window.1 uses5 slots',
        'Finite normal arithmetic only; floating exception/subnormal corner cases excluded']}
    output.parent.mkdir(parents=True,exist_ok=True);output.write_text(json.dumps(result,indent=2)+'\n');return result
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--dol',type=Path,required=True);p.add_argument('--output',type=Path,required=True);p.add_argument('--cases',type=int,default=4096)
    a=p.parse_args();print(json.dumps(verify(a.dol,a.output,a.cases),indent=2))
