#!/usr/bin/env python3
"""Original eModel/solid header getters and bExpandBoundingBox scene union."""
import argparse
import ctypes as C
import json
from pathlib import Path
import struct
import subprocess
import tempfile
from vehicle_ppc_reference import OriginalPpcReference,DOL_SHA256

ROOT=Path(__file__).resolve().parents[1]
class Bounds(C.Structure):
    _fields_=[('data',C.c_void_p),('bytes',C.c_size_t),('count',C.c_uint32),('scene_crc',C.c_uint32),('flags',C.c_uint32),
        ('car_type',C.c_uint32),('car_info_crc',C.c_uint32),
        ('low',C.c_float*3),('high',C.c_float*3)]
def verify(a):
    from unicorn.ppc_const import UC_PPC_REG_5,UC_PPC_REG_6
    ref=OriginalPpcReference(a.dol.read_bytes());ref.allowed=((0x80060f80,0x80060fac),(0x80061074,0x80061108),
        (0x800f69a8,0x800f6a00),(0x800f6ddc,0x800f6e10));ref.write_ranges=((0x81600000,0x81610000),)
    u=ref.uc;low=0x81601000;high=0x81601010;model=0x81602000;solid=0x81603000;part_low=0x81604000;part_high=0x81604010
    u.mem_write(model,bytes(12)+struct.pack('>I',solid))
    with tempfile.TemporaryDirectory() as td:
        so=Path(td)/'header-bounds.so'
        subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-pedantic','-shared','-fPIC',
            '-I'+str(ROOT/'include'),str(ROOT/'source_bmw/mw_header_bounds.c'),'-lm','-o',str(so)],check=True)
        lib=C.CDLL(str(so));lib.mw_header_bounds_open.argtypes=[C.POINTER(Bounds),C.c_void_p,C.c_size_t,C.c_uint32];lib.mw_header_bounds_open.restype=C.c_bool
        models=[];getters=unions=0
        for directory in sorted(a.directory.iterdir()):
            if not directory.is_dir():continue
            manifest=json.loads((directory/'manifest.json').read_text());raw=(directory/'body.nhb').read_bytes()
            storage=C.create_string_buffer(raw);native=Bounds();assert lib.mw_header_bounds_open(C.byref(native),storage,len(raw),int(manifest['scene_crc'],16))
            ref._call(0x80060f80,low,r4=high)
            for record in manifest['source_parts']:
                original_low=record['minimum_source'];original_high=record['maximum_source']
                u.mem_write(solid+0x20,struct.pack('>3f',*original_low));u.mem_write(solid+0x30,struct.pack('>3f',*original_high))
                u.reg_write(UC_PPC_REG_5,part_high)
                if ref._call(0x800f69a8,model,r4=part_low)!=1:raise ValueError('Original eModel header getter rejected')
                if bytes(u.mem_read(part_low,12))!=struct.pack('>3f',*original_low)or bytes(u.mem_read(part_high,12))!=struct.pack('>3f',*original_high):
                    raise ValueError('Original header getter changed coordinates')
                getters+=1
                for _ in range(record['occurrences']):
                    u.reg_write(UC_PPC_REG_5,part_low);u.reg_write(UC_PPC_REG_6,part_high)
                    ref._call(0x80061074,low,r4=high);unions+=1
            expected=bytes(u.mem_read(low,12))+bytes(u.mem_read(high,12));actual=struct.pack('>6f',*native.low,*native.high)
            if actual!=expected:raise ValueError(('Original source header union mismatch',directory.name,actual.hex(),expected.hex()))
            if native.car_type!=manifest['source_car_type']:raise ValueError('Original source car type differs')
            models.append(dict(model=directory.name,headers=native.count,scene_crc=manifest['scene_crc'],flags=native.flags,source_car_type=native.car_type))
        report=dict(dol_sha256=DOL_SHA256,models=models,original_header_getters=getters,original_union_calls=unions,mismatches=0,
            source_functions=['eModel.GetBoundingBox800F69A8','eSolid.GetBoundingBox800F6DDC','bInitBoundingBox80060F80','bExpandBoundingBox80061074'],
            boundary='Scene.json selected rendered part set, including explicitly marked native BMW tire mapping; not complete original RideInfo/LOD selection')
        a.output.write_text(json.dumps(report,indent=2)+'\n');return report
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--dol',type=Path,required=True)
    p.add_argument('--directory',type=Path,required=True);p.add_argument('--output',type=Path,required=True)
    print(json.dumps(verify(p.parse_args()),indent=2))
