#!/usr/bin/env python3
"""Compare source pvehicle part maxima and endpoint selection with original code.

Typed Attrib field/element ownership is supplied from fresh original database
parsing. GetPartMap/GetMaxLevel, type/count guards, endpoint policy and RefSpec
copies execute unchanged. No collection-graph installation is claimed.
"""
import argparse
import ctypes as C
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import tempfile
from build_upgrade_parts import source_maps,part_record
from verify_upgrade_blend import Reference as BlendReference,Plan
from vehicle_attributes import VehicleAttributes
from vehicle_dol import DolImage
from vehicle_vlt_hash import vlt_hash
from vehicle_verify_original import ATTR_SHA

ROOT=Path(__file__).resolve().parents[1]
class Pack(C.Structure):_fields_=[('data',C.c_void_p),('bytes',C.c_size_t),('count',C.c_uint32)]
class Part(C.Structure):
    _fields_=[(x,C.c_uint32) for x in ('physical','kind','cls','reference_field','maximum_field','current_field','junkman_field')]+[('maximum',C.c_int32),('references',C.c_uint32)]
class Resolved(C.Structure):_fields_=[('part',Part),('plan',Plan),('lower_key',C.c_uint32),('upper_key',C.c_uint32)]
class Reference(BlendReference):
    def __init__(self,raw):
        super().__init__(raw);self.mode=None
        self.extra_allowed+=((0x802217ec,0x80221838),(0x80222f20,0x80222fb0),
                             (0x80223100,0x802231a0),(0x8005812c,0x8005815c))
    def _hook(self,u,pc,size,user):
        r=self.reg
        def result(value=None):
            if value is not None:u.reg_write(r.UC_PPC_REG_3,value)
            u.reg_write(r.UC_PPC_REG_PC,u.reg_read(r.UC_PPC_REG_LR))
        if pc==0x800583d0:result();return
        if pc==0x80056c74:
            key=u.reg_read(r.UC_PPC_REG_4)
            assert key==self.record['maximum_field' if self.mode=='maximum' else 'reference_field']
            result(1);return
        if pc==0x801d24c8:
            assert self.mode=='maximum' and u.reg_read(r.UC_PPC_REG_4)==0
            result(0x60001000);return
        if pc==0x800584c8:result();return
        if pc==0x80058610:result(vlt_hash('Attrib::RefSpec'));return
        if pc==0x8005865c:result(len(self.record['references']));return
        if pc==0x8022a288:
            index=u.reg_read(r.UC_PPC_REG_4);assert index<len(self.record['references'])
            result(0x60004000+index*12);return
        return super()._hook(u,pc,size,user)
    def maximum(self,record):
        self.record=record;self.mode='maximum';self.reset();u=self.u;r=self.reg
        u.mem_write(0x60001000,struct.pack('>i',record['maximum_level']))
        u.reg_write(r.UC_PPC_REG_3,0x60005000);u.reg_write(r.UC_PPC_REG_4,record['source_type'])
        u.reg_write(r.UC_PPC_REG_LR,0x6000fff0)
        self.fragment(0x80222f20,0x6000fff0);return C.c_int32(u.reg_read(r.UC_PPC_REG_3)).value
    def endpoint_keys(self,record):
        self.record=record;self.mode='references';self.reset();u=self.u;r=self.reg
        for i,ref in enumerate(record['references']):u.mem_write(0x60004000+i*12,struct.pack('>3I',ref['class_key'],ref['collection_key'],0))
        for reg,value in ((24,0x60002000),(25,0x60002000),(26,record['reference_field']),(27,0x60005000)):
            u.reg_write(r.UC_PPC_REG_0+reg,value)
        self.fragment(0x80223100,0x802231a0)
        return tuple(struct.unpack('>I',u.mem_read(0x7000f000+off,4))[0] for off in (0x34,0x44))

def verify(a):
    raw=a.packet.read_bytes();manifest=json.loads((a.packet.parent/'manifest.json').read_text())
    if hashlib.sha256(raw).hexdigest()!=manifest['sha256']:raise ValueError('Private source part packet differs')
    attributes=a.attributes.read_bytes()
    if hashlib.sha256(attributes).hexdigest()!=ATTR_SHA:raise ValueError('Original attributes differ')
    db=VehicleAttributes(attributes);dol=a.dol.read_bytes();ref=Reference(dol);maps=source_maps(DolImage(dol))
    with tempfile.TemporaryDirectory() as td:
        so=Path(td)/'parts.so'
        subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-ffp-contract=off','-shared','-fPIC',
            '-I'+str(ROOT/'include'),str(ROOT/'source_bmw/mw_upgrade_parts.c'),str(ROOT/'source_bmw/mw_upgrade_blend.c'),'-lm','-o',str(so)],check=True)
        lib=C.CDLL(str(so));lib.mw_upgrade_parts_open.argtypes=[C.POINTER(Pack),C.c_void_p,C.c_size_t];lib.mw_upgrade_parts_open.restype=C.c_bool
        lib.mw_upgrade_parts_get.argtypes=[C.POINTER(Pack),C.c_uint32,C.c_uint32,C.POINTER(Part)];lib.mw_upgrade_parts_get.restype=C.c_bool
        lib.mw_upgrade_parts_plan.argtypes=[C.POINTER(Pack),C.c_uint32,C.c_uint32,C.c_int32,C.c_int32,C.POINTER(Resolved)];lib.mw_upgrade_parts_plan.restype=C.c_bool
        buffer=C.create_string_buffer(raw);packet=Pack();assert lib.mw_upgrade_parts_open(C.byref(packet),buffer,len(raw))
        maxima=plans=absent=null_endpoints=0
        for (cls,key),physical in sorted(db.collections.items()):
            if cls!=vlt_hash('pvehicle'):continue
            for m in maps:
                original=part_record(db,physical,m);part=Part()
                found=lib.mw_upgrade_parts_get(C.byref(packet),key,m['source_type'],C.byref(part))
                if original is None:assert not found;absent+=1;continue
                assert found and (part.physical,part.kind,part.cls)==(key,m['source_type'],m['class_key'])
                assert part.maximum==ref.maximum(original)==original['maximum_level']
                assert (part.reference_field,part.maximum_field,part.current_field,part.junkman_field)==tuple(m[x] for x in ('reference_field','maximum_field','current_field','junkman_field'))
                assert part.references==len(original['references']);maxima+=1
                if part.maximum>0 and part.references>1:
                    lower,upper=ref.endpoint_keys(original)
                    if not lower or not upper:
                        resolved=Resolved();assert not lib.mw_upgrade_parts_plan(C.byref(packet),key,part.kind,0,1,C.byref(resolved))
                        null_endpoints+=1;continue
                    for level in range(1,part.maximum+1):
                        resolved=Resolved();assert lib.mw_upgrade_parts_plan(C.byref(packet),key,part.kind,0,level,C.byref(resolved)),(original['physical_name'],part.kind,level,lower,upper)
                        fraction=ref.normalize(level,part.maximum)
                        assert (resolved.lower_key,resolved.upper_key)==(lower,upper)
                        assert struct.pack('>f',resolved.plan.fraction)==struct.pack('>f',fraction)
                        assert resolved.plan.upper_direct==(level==part.maximum)
                        plans+=1
        return dict(original_maximum_calls=maxima,original_endpoint_and_level_plans=plans,
            absent_reference_fields=absent,null_endpoint_categories=null_endpoints,mismatches=0,source_sha256=manifest['source_sha256'],
            limits=['Fresh original typed Attrib lookup/element ownership supplied; original map/max/selection/normalization code unchanged',
                    'Does not install interior Attrib graphs, perform shop purchases or admit upgraded driving'])
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for name in ('packet','attributes','dol','output'):p.add_argument('--'+name,type=Path,required=True)
    a=p.parse_args();report=verify(a);a.output.write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
