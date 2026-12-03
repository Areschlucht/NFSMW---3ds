#!/usr/bin/env python3
"""Private256-I8 response tables from actual GC curves and clamp/linear lookup."""
import argparse
import ctypes as C
import hashlib
import json
from pathlib import Path
import subprocess
import tempfile
from visual_look_reference import Constants,Looks,Look,load,ROOT
class Sampler(C.Structure):
    _fields_=[('wrap_s',C.c_int),('wrap_t',C.c_int),('linear',C.c_bool)]

def build(packet,output):
    data=packet.read_bytes();output.mkdir(parents=True,exist_ok=True)
    with tempfile.TemporaryDirectory()as tmp:
        so=Path(tmp)/'frame.so';subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-pedantic','-ffp-contract=off','-shared','-fPIC','-I'+str(ROOT/'include'),str(ROOT/'source_bmw/mw_original_visual_look.c'),str(ROOT/'source_bmw/mw_original_visual_frame.c'),'-lm','-o',str(so)],check=True)
        lib=load(so);lib.mw_original_visual_response.argtypes=[C.c_void_p,C.c_size_t,C.POINTER(Sampler),C.c_void_p,C.c_void_p];lib.mw_original_visual_response.restype=C.c_bool
        buffer=C.create_string_buffer(data);looks=Looks();assert lib.mw_original_visual_looks_open(C.byref(looks),buffer,len(data));rows=[]
        for i in range(looks.count):
            p=Look();assert lib.mw_original_visual_look_get(C.byref(looks),i,C.byref(p))
            k=Constants();assert lib.mw_original_visual_constants(C.byref(p),C.byref(k))
            table=C.create_string_buffer(16384);assert lib.mw_original_visual_lookup(C.byref(p),False,False,table,len(table))
            black=(C.c_ubyte*256)();colour=(C.c_ubyte*256)();sampler=Sampler(0,0,True)
            assert lib.mw_original_visual_response(table,len(table),C.byref(sampler),black,colour)
            blob=bytes(black)+bytes(colour);name=p.name.decode();(output/(name+'.response')).write_bytes(blob)
            rows.append(dict(name=name,key=f'{p.key:08x}',response_sha256=hashlib.sha256(blob).hexdigest(),black=list(black),colour=list(colour),
                desaturation=list(k.desaturation),tint=list(k.tint),glow=list(k.glow)))
        report=dict(schema=1,packet_sha256=hashlib.sha256(data).hexdigest(),sampler='original clampS/clampT,linear,nomips',
            source_sampler='eInitContrastSurface801092DC -> InitImage8026C2A8 -> GXInitTexObjLOD8033EA2C',
            sampler_numeric_reference='Dolphin software GX signed17.7 coordinate and7fractionalbit bilinear rules; console pixel comparison remains separate',profiles=rows)
        (output/'response-manifest.json').write_text(json.dumps(report,indent=2)+'\n');return report
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--packet',type=Path,required=True);p.add_argument('--output',type=Path,required=True);a=p.parse_args();r=build(a.packet,a.output);print(json.dumps({'profiles':len(r['profiles']),'bytes_per_profile':512}))
