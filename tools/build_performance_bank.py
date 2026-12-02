#!/usr/bin/env python3
"""Build/verify disjoint source component patches for actual installed profiles.

No original assets or generated private profile bytes are committed. Every
selected component is generated through the recovered performance Attrib graph;
overlapping role writes reject rather than choosing an arbitrary winner.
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
from build_upgrade_parts import source_maps,part_record
from vehicle_attributes import VehicleAttributes
from vehicle_dol import DolImage
from vehicle_upgrade_graph import PerformanceGraph
from build_vehicle_runtime import export as runtime_export,BANK_SHA
from build_vehicle_source import export as owner_export
from build_vehicle_body_spec import export as body_export
from vehicle_ppc_reference import DOL_SHA256
from vehicle_verify_original import ATTR_SHA

ROOT=Path(__file__).resolve().parents[1]
PROFILES=('m3gtre46careerstart','cobaltss','gti','is300','punto')
CRC_BYTES=set(range(12,16))|set(range(140,144))|set(range(476,480))|set(range(1096,1100))
class Bank(C.Structure):_fields_=[('data',C.c_void_p),('bytes',C.c_size_t),('count',C.c_uint32)]
class Profile(C.Structure):
    _fields_=[(name,C.c_ubyte*size) for name,size in [('runtime',1084),('wheels',336),('mechanical',156),('body',352),('owner',112)]]+[('physical_key',C.c_uint32),('levels',C.c_uint32*7)]

def export_profile(a,name,levels):
    with PerformanceGraph(a.attributes,a.dol,name,levels) as graph:
        runtime,runtime_report=runtime_export(a.attributes,a.dol,a.body_report,a.bundle,name,graph.indices,db=graph.db)
        owner,owner_report=owner_export(a.attributes,a.dol,name,graph.indices['chassis'],db=graph.db)
        body,body_report=body_export(graph.db,name)
        plan=[dict(name=p['name'],installed_level=p['installed_level'],selection=p['selection'],component_key=p['component_key']) for p in graph.plan]
    if struct.unpack_from('<I',owner,16)[0]!=struct.unpack_from('<I',runtime,16)[0] or struct.unpack_from('<I',owner,20)[0]!=struct.unpack_from('<I',runtime,156)[0]:
        raise ValueError('Generated owner/physics source identities differ')
    return dict(runtime=runtime,wheels=runtime[128:464],mechanical=runtime[464:620],body=body,owner=owner),plan

def build(a):
    raw=a.attributes.read_bytes();dol=a.dol.read_bytes();bundle=a.bundle.read_bytes()
    if hashlib.sha256(raw).hexdigest()!=ATTR_SHA or hashlib.sha256(dol).hexdigest()!=DOL_SHA256 or hashlib.sha256(bundle).hexdigest()!=BANK_SHA:
        raise ValueError('Original source revision differs')
    db=VehicleAttributes(raw);maps=source_maps(DolImage(dol));names=[m['name'] for m in maps]
    profiles=sorted(PROFILES,key=lambda name:db.find('pvehicle',name)['key']);data=bytearray(128+len(profiles)*40);evidence=[]
    all_variants=0
    for row_index,name in enumerate(profiles):
        physical=db.find('pvehicle',name);zero={n:0 for n in names};base,base_plan=export_profile(a,name,zero)
        combined=base['runtime']+base['owner'];role_at=len(data);data.extend(bytes(112));roles=[];owned={}
        for kind,m in enumerate(maps):
            record=part_record(db,physical,m);maximum=record['maximum_level']
            if not 0<=maximum<=8:raise ValueError('Unsupported actual package maximum')
            variant_at=len(data);data.extend(bytes((maximum+1)*16));variants=[];union=set()
            for level in range(maximum+1):
                levels=dict(zero);levels[m['name']]=level
                variant,plan=(base,base_plan) if not level else export_profile(a,name,levels)
                if variant['body']!=base['body']:raise ValueError('A component modified immutable source rigidbody specification')
                candidate=variant['runtime']+variant['owner']
                patches=[(offset,value) for offset,value in enumerate(candidate) if offset not in CRC_BYTES and value!=combined[offset]]
                for offset,value in patches:
                    if offset in owned and owned[offset]!=kind:raise ValueError(('Component byte dependencies overlap',name,m['name'],offset))
                    owned[offset]=kind;union.add(offset)
                patch_at=len(data)
                for offset,value in patches:data.extend(struct.pack('<HBB',offset,value,0))
                struct.pack_into('<4I',data,variant_at+level*16,level,len(patches),patch_at,0)
                variants.append(dict(level=level,patch_count=len(patches),files_sha256={k:hashlib.sha256(v).hexdigest() for k,v in variant.items()},
                    selected_component=plan[kind]))
                all_variants+=1
            struct.pack_into('<4I',data,role_at+kind*16,kind,maximum,maximum+1,variant_at)
            roles.append(dict(source_type=kind,name=m['name'],actual_maximum=maximum,variant_count=maximum+1,
                owned_offsets=sorted(union),variants=variants))
        offsets=[]
        for key in ('runtime','owner','body'):offsets.append(len(data));data.extend(base[key])
        struct.pack_into('<10I',data,128+row_index*40,physical['key'],*offsets,role_at,7,
            *[struct.unpack_from('<I',base[k],12)[0] for k in ('runtime','owner','body')],0)
        evidence.append(dict(profile=name,physical_key=f'{physical["key"]:08x}',base_files_sha256={k:hashlib.sha256(v).hexdigest() for k,v in base.items()},
            roles=roles,non_crc_role_offset_overlap=0))
    struct.pack_into('<4s7I',data,0,b'NPB1',1,len(data),0,len(profiles),128,40,7)
    data[32:64]=bytes.fromhex(ATTR_SHA);data[64:96]=bytes.fromhex(DOL_SHA256);data[96:128]=bytes.fromhex(BANK_SHA)
    struct.pack_into('<I',data,12,zlib.crc32(data[16:]))
    # Validate canonical packing and independently regenerate whole mixed recipes.
    combinations=0;rng=random.Random(0x80221e54)
    with tempfile.TemporaryDirectory() as td:
        so=Path(td)/'bank.so'
        subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-shared','-fPIC','-I'+str(ROOT/'include'),
            str(ROOT/'source_bmw/mw_performance_bank.c'),'-o',str(so)],check=True)
        lib=C.CDLL(str(so));lib.mw_performance_bank_open.argtypes=[C.POINTER(Bank),C.c_void_p,C.c_size_t];lib.mw_performance_bank_open.restype=C.c_bool
        lib.mw_performance_bank_assemble.argtypes=[C.POINTER(Bank),C.c_uint32,C.POINTER(C.c_uint32),C.POINTER(Profile)];lib.mw_performance_bank_assemble.restype=C.c_bool
        buffer=C.create_string_buffer(bytes(data));bank=Bank();assert lib.mw_performance_bank_open(C.byref(bank),buffer,len(data))
        for p in evidence:
            maxima=[r['actual_maximum'] for r in p['roles']]
            recipes=[[0]*7,maxima,[int(x>0) for x in maxima]]+[[rng.randrange(x+1) for x in maxima] for _ in range(a.combinations)]
            for recipe in recipes:
                out=Profile();levels=(C.c_uint32*7)(*recipe);key=int(p['physical_key'],16)
                assert lib.mw_performance_bank_assemble(C.byref(bank),key,levels,C.byref(out))
                expected,_=export_profile(a,p['profile'],dict(zip(names,recipe)))
                for name in expected:
                    if bytes(getattr(out,name))!=expected[name]:raise ValueError(('Mixed source-profile assembly differs',p['profile'],recipe,name))
                assert out.physical_key==key and list(out.levels)==recipe
                combinations+=1
    report=dict(format='NPB1',profiles=len(profiles),variants=all_variants,bytes=len(data),sha256=hashlib.sha256(data).hexdigest(),
        source_sha256=dict(attributes=ATTR_SHA,dol=DOL_SHA256,collision_bundle=BANK_SHA),
        mixed_full_graph_profile_comparisons=combinations,non_crc_role_offset_overlap=0,provenance=evidence,
        limits=['Generated through recovered source-specialized required numeric Attrib graph; source whole-constructor comparisons remain separate evidence',
                'Runtime temporary mutable component identities use deterministic native keys',
                'No purchase/save commit or live upgraded driving activation is performed by this offline builder'])
    a.output.mkdir(parents=True,exist_ok=True);target=a.output/'performance-bank.npb'
    if target.exists() and target.read_bytes()!=data:raise ValueError('Existing private performance bank differs')
    target.write_bytes(data);(a.output/'manifest.json').write_text(json.dumps(report,indent=2)+'\n')
    return report
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for name in ('attributes','dol','body-report','bundle','output'):p.add_argument('--'+name,type=Path,required=True)
    p.add_argument('--combinations',type=int,default=16);a=p.parse_args();r=build(a)
    print(json.dumps({k:r[k] for k in ('format','profiles','variants','bytes','sha256','mixed_full_graph_profile_comparisons')}))
