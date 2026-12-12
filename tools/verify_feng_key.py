#!/usr/bin/env python3
"""Compare bounded native FEng track evaluation to unpatched original code.

Original assets/debug binaries stay private. Quaternion callbacks execute the
original FEng scalar providers, making that dependency explicit rather than
substituting host acos/sin/sqrt. This is a key evaluator test, not script/event
or frontend-rendering parity.
"""
import argparse
import ctypes as C
import hashlib
import json
import math
from pathlib import Path
import random
import struct
import subprocess
import tempfile

from map_recovery_contact_reference import OriginalContactReference
from vehicle_dolphin_frsqrte import DolphinFrsqrteReference
from unicorn import ppc_const as r

DOL_SHA256='33c5eae699f871beac059b6932475cad5e9f610bb2b2298e046d043757b94166'


def f32(x): return C.c_float(x).value
def word(x): return struct.unpack('=I',struct.pack('=f',x))[0]
def count_for(kind): return {1:1,2:1,3:2,4:3,5:4,6:4}[kind]


class Key(C.Structure):
    _fields_=[('time_units',C.c_int32),('words',C.c_uint32*4)]


class Track(C.Structure):
    _fields_=[('parameter_type',C.c_uint8),('parameter_size',C.c_uint8),
              ('interpolation',C.c_uint8),('action',C.c_uint8),
              ('length_time_units',C.c_int32),('keys',C.POINTER(Key)),
              ('key_count',C.c_size_t)]


Scalar=C.CFUNCTYPE(C.c_bool,C.c_float,C.POINTER(C.c_float),C.c_void_p)


class Math(C.Structure):
    _fields_=[('arc_cosine',Scalar),('sine',Scalar),('square_root',Scalar),('context',C.c_void_p)]


class Reference(OriginalContactReference):
    def __init__(self,raw,oracle):
        super().__init__(raw,oracle)
        self.extra_allowed=((0x80182420,0x80183314),(0x80183678,0x80183768),
                            (0x8018e850,0x8018e8ac),(0x801889fc,0x80188a1c),
                            (0x803147c0,0x80314864),(0x80188aa4,0x80188b78),
                            (0x8005ce20,0x8005cf28),(0x8005d0a0,0x8005d1f0))
        self.u.reg_write(r.UC_PPC_REG_13,0x80506dc0)
        self.u.reg_write(r.UC_PPC_REG_2,0x80516dc0)

    def call(self,address):
        self.u.reg_write(r.UC_PPC_REG_1,0x7000ff00)
        self.u.reg_write(r.UC_PPC_REG_LR,0x6000fff0)
        self.u.emu_start(address,0x6000fff0,count=100000)
        if self.u.reg_read(r.UC_PPC_REG_PC)!=0x6000fff0:
            raise ValueError('Original key evaluator instruction budget')

    def scalar(self,address,x):
        self.putfloating(1,x)
        self.call(address)
        return f32(self.floating(1))

    def evaluate(self,track,time):
        packet=bytearray(56)
        packet[:4]=bytes([track.parameter_type,track.parameter_size,track.interpolation,track.action])
        struct.pack_into('>I',packet,4,track.length_time_units<<8)
        key=track.keys[0]
        struct.pack_into('>i4I',packet,20,key.time_units,*key.words)
        for i in range(1,track.key_count):
            at=0x60001000+(i-1)*32
            nxt=at+32 if i+1<track.key_count else 0
            prev=at-32 if i>1 else 0
            key=track.keys[i]
            self.u.mem_write(at,struct.pack('>IIIi4I',nxt,prev,0,key.time_units,*key.words))
        if track.key_count>1:
            struct.pack_into('>II',packet,44,0x60001000,0x60001000+(track.key_count-2)*32)
        self.u.mem_write(0x60000000,bytes(packet))
        self.u.mem_write(0x60005000,struct.pack('>4I',*[0x5a5a5a5a]*4))
        self.u.reg_write(r.UC_PPC_REG_3,0x60000000)
        self.u.reg_write(r.UC_PPC_REG_4,time&0xffffffff)
        self.u.reg_write(r.UC_PPC_REG_5,0x60005000)
        self.call(0x80183254 if track.interpolation==0 else 0x80182420)
        return bytes(self.u.mem_read(0x60005000,16))


def make_track(kind,length,times,values,interpolation=1,action=0):
    keys=(Key*len(times))()
    for k,time,value in zip(keys,times,values):
        k.time_units=time
        for i,x in enumerate(value): k.words[i]=(x&0xffffffff) if kind in (1,6) else word(x)
    track=Track(kind,count_for(kind)*4,interpolation,action,length,keys,len(times))
    track._owner=keys
    return track


def random_tracks(rng,total):
    for case in range(total):
        kind=case%6+1;n=count_for(kind)
        length=rng.randrange(1,7201)
        times=[-1]+sorted(rng.randrange(length+1) for _ in range(rng.randrange(0,7)))
        quat_origin=[rng.gauss(0,1) for _ in range(4)]
        quat_length=math.sqrt(sum(x*x for x in quat_origin))
        quat_origin=[x/quat_length for x in quat_origin]
        values=[]
        for time in times:
            if kind in (1,6): value=[rng.randrange(-255,256) for _ in range(n)]
            elif kind==5:
                # Exercise both spherical and near-aligned original branches.
                value=([rng.gauss(0,1) for _ in range(4)] if case%12<6 else
                       [x+rng.uniform(-.001,.001) for x in quat_origin])
                norm=math.sqrt(sum(x*x for x in value))
                value=[f32(x/norm) for x in value]
            else: value=[f32(rng.uniform(-500,500)) for _ in range(n)]
            values.append(value)
        action=(case//6)%2 | (128 if case%3==0 else 0)
        interpolation=0 if case%11==0 else (3 if case%7==0 else 1)
        track=make_track(kind,length,times,values,interpolation,action)
        tests={-1,0,length,length+1,length*2}
        for t in times[1:]: tests.update((t-1,t,t+1))
        tests.add(rng.randrange(length+1))
        yield track,sorted(tests)


def authored_tracks(directory,limit):
    seen=set();emitted=0
    for filename in sorted(directory.glob('*.fng.json')):
        package=json.loads(filename.read_text())
        if package['source_sha256'] in seen: continue
        seen.add(package['source_sha256'])
        if package['time_units_per_second']!=1200: raise ValueError('Wrong source time units')
        for obj in package['objects']:
            for script in obj['scripts']:
                for track in script['tracks']:
                    if not track.get('keys') or track['parameter_type'] not in range(1,7): continue
                    keys=(Key*len(track['keys']))()
                    for k,raw in zip(keys,track['keys']):
                        k.time_units=raw['time_units']
                        data=bytes.fromhex(raw['raw_hex'])
                        if len(data)!=track['parameter_size']: raise ValueError('Actual source key size')
                        for i in range(len(data)//4):k.words[i]=struct.unpack_from('<I',data,i*4)[0]
                    native=Track(track['parameter_type'],track['parameter_size'],track['interpolation'],
                                 track['action'],track['length_time_units'],keys,len(keys))
                    native._owner=keys
                    times={0,native.length_time_units}
                    for k in keys[1:]:times.update((k.time_units-1,k.time_units,k.time_units+1))
                    yield native,sorted(times)
                    emitted+=1
                    if emitted>=limit:return


def verify(args):
    raw=args.dol.read_bytes()
    if hashlib.sha256(raw).hexdigest()!=DOL_SHA256: raise ValueError('Wrong original executable')
    root=Path(__file__).resolve().parents[1]
    with tempfile.TemporaryDirectory(prefix='mw-feng-key-') as name, DolphinFrsqrteReference(args.dolphin_reference) as oracle:
        library=Path(name)/'key.so'
        native_sources=['mw_feng_key.c']
        if args.native_math:native_sources.extend(('mw_feng_math.c','mw_gekko_math.c','mw_original_camera_placement.c'))
        subprocess.run(['cc','-shared','-fPIC','-O2','-fno-fast-math','-ffp-contract=off',
                        '-Wall','-Wextra','-Werror','-I'+str(root/'include'),
                        *[str(root/'source_bmw'/f) for f in native_sources],'-lm','-o',str(library)],check=True)
        lib=C.CDLL(str(library));fn=lib.mw_feng_key_evaluate
        fn.argtypes=[C.POINTER(Track),C.c_int32,C.POINTER(Math),C.POINTER(C.c_uint32)]
        fn.restype=C.c_int
        reference=Reference(raw,oracle)
        callback_errors=[]
        def callback(address):
            @Scalar
            def invoke(x,out,unused):
                try: out[0]=reference.scalar(address,x);return True
                except Exception as error: callback_errors.append(str(error));return False
            return invoke
        callbacks=[callback(a) for a in (0x80188b24,0x80188b04,0x80188aa4)]
        math_context=Math(*callbacks,None)
        if args.native_math:
            from build_feng_math import build_feng_math
            class Pack(C.Structure):
                _fields_=[('data',C.c_void_p),('bytes',C.c_size_t)]
            converted=build_feng_math(raw);pack_bytes=C.create_string_buffer(converted);pack=Pack()
            lib.mw_feng_math_open.argtypes=[C.POINTER(Pack),C.c_void_p,C.c_size_t]
            lib.mw_feng_math_open.restype=C.c_bool
            lib.mw_feng_math_bind.argtypes=[C.POINTER(Pack),C.POINTER(Math)]
            lib.mw_feng_math_bind.restype=C.c_bool
            if not lib.mw_feng_math_open(C.byref(pack),pack_bytes,len(converted)) or not lib.mw_feng_math_bind(C.byref(pack),C.byref(math_context)):
                raise AssertionError('Native FEng math source pack rejected')
        counts={'synthetic':0,'authored':0};by_type={str(i):0 for i in range(1,7)}
        sources=[('synthetic',random_tracks(random.Random(0x80182420),args.cases))]
        if args.layouts:sources.append(('authored',authored_tracks(args.layouts,args.authored_limit)))
        for source,tracks in sources:
            for case,(track,times) in enumerate(tracks):
                for time in times:
                    expected=reference.evaluate(track,time)
                    actual=(C.c_uint32*4)(*[0x5a5a5a5a]*4)
                    status=fn(C.byref(track),time,C.byref(math_context),actual)
                    if status!=1 or struct.pack('>4I',*actual)!=expected:
                        raise AssertionError((source,case,time,track.parameter_type,track.interpolation,
                                              track.action,status,expected.hex(),struct.pack('>4I',*actual).hex(),
                                              [(k.time_units,list(k.words)) for k in track._owner],callback_errors))
                    counts[source]+=1;by_type[str(track.parameter_type)]+=1
        track=make_track(4,100,[-1,0,100],[[0,0,0],[1,2,3],[4,5,6]])
        invalid=[]
        for field,x in [('parameter_type',0),('parameter_size',8),('interpolation',2),('action',2),
                        ('length_time_units',-1),('key_count',0),('key_count',65537)]:
            bad=Track.from_buffer_copy(track);setattr(bad,field,x);invalid.append(bad)
        invalid.append(make_track(4,100,[-1,100,0],[[0,0,0],[1,2,3],[4,5,6]]))
        invalid.append(make_track(4,100,[-1,0,100],[[0,0,0],[math.nan,2,3],[4,5,6]]))
        invalid.append(make_track(2,100,[-1,0,100],[[math.inf],[0],[0]]))
        for bad in invalid:
            actual=(C.c_uint32*4)(1,2,3,4)
            if fn(C.byref(bad),50,None,actual)==1 or list(actual)!=[1,2,3,4]:
                raise AssertionError('Invalid/unsupported track modified output')
        actual=(C.c_uint32*4)(1,2,3,4)
        if fn(None,0,None,actual)!=0 or fn(C.byref(track),0,None,None)!=0:raise AssertionError('Null contract')
        for time in (-0x800000,0x800000):
            if fn(C.byref(track),time,None,actual)!=0 or list(actual)!=[1,2,3,4]:
                raise AssertionError('Out-of-domain time modified output')
        quaternion=make_track(5,100,[-1,0,100],[[0,0,0,1],[0,0,0,1],[0,0,.2,.98]])
        if fn(C.byref(quaternion),50,None,actual)!=-1 or list(actual)!=[1,2,3,4]:
            raise AssertionError('Missing source quaternion math not explicit')
    return {'source_sha256':DOL_SHA256,'source_time_units_per_second':1200,
            'quaternion_math':'native original providers' if args.native_math else 'original instruction callbacks',
            'comparisons':counts,'comparisons_by_parameter_type':by_type,'bit_mismatches':0,
            'invalid_unsupported_contract_cases':len(invalid)+5,
            'limits':['No script selection/chaining/events, object transforms or rendering parity',
                      'Existing offline PPC/Gekko numeric model; not a console trace']}


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('dol',type=Path);p.add_argument('dolphin_reference',type=Path)
    p.add_argument('--cases',type=int,default=300)
    p.add_argument('--layouts',type=Path);p.add_argument('--authored-limit',type=int,default=2000)
    p.add_argument('--native-math',action='store_true',help='Use native original math with privately converted lookup')
    p.add_argument('--output',type=Path);a=p.parse_args()
    if not 1<=a.cases<=10000 or not 1<=a.authored_limit<=100000:p.error('case limits out of range')
    report=json.dumps(verify(a),indent=2)+'\n'
    if a.output:a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_text(report)
    print(report,end='')


if __name__=='__main__':main()
