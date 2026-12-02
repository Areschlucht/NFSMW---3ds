#!/usr/bin/env python3
"""Source-specialized performance Attrib graph for offline installed profiles.

This interprets the seven observed required-layout numeric component classes.
It deliberately refuses optional/unsupported schemas rather than guessing the
general Attrib heap, iterator or unsupported-type behavior. Original inputs stay
unchanged. Generated mutable identities are native export identities, not the
original process's transient GenerateUniqueKey values.
"""
import copy
import ctypes as C
import hashlib
from pathlib import Path
import struct
import subprocess
import tempfile
import zlib
from build_upgrade_parts import source_maps,part_record
from vehicle_attributes import VehicleAttributes
from vehicle_dol import DolImage
from vehicle_ppc_reference import DOL_SHA256
from vehicle_verify_original import ATTR_SHA
from vehicle_vlt_hash import vlt_hash

ROOT=Path(__file__).resolve().parents[1]
NUMERIC={'EA::Reflection::Float':('float',1),'EA::Reflection::Int32':('int',1),'AxlePair':('axles',2)}
class Plan(C.Structure):
    _fields_=[('action',C.c_int),('level',C.c_int32),('lower',C.c_uint32),('upper',C.c_uint32),('fraction',C.c_float),('upper_direct',C.c_bool)]

class NativeBlend:
    def __init__(self):
        self.tmp=tempfile.TemporaryDirectory();target=Path(self.tmp.name)/'upgrade.so'
        subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-ffp-contract=off','-shared','-fPIC',
            '-I'+str(ROOT/'include'),str(ROOT/'source_bmw/mw_upgrade_blend.c'),'-lm','-o',str(target)],check=True)
        self.lib=C.CDLL(str(target));self.lib.mw_upgrade_plan.argtypes=[C.c_int32,C.c_int32,C.c_int32,C.c_uint32,C.POINTER(Plan)];self.lib.mw_upgrade_plan.restype=C.c_bool
        for suffix,_ in NUMERIC.values():
            fn=getattr(self.lib,'mw_upgrade_blend_'+suffix);fn.argtypes=[C.c_void_p,C.c_void_p,C.c_float,C.c_void_p];fn.restype=C.c_bool
    def close(self):self.tmp.cleanup()
    def plan(self,level,maximum,count):
        p=Plan()
        if not self.lib.mw_upgrade_plan(0,level,maximum,count,C.byref(p)):raise ValueError('Original installed-level plan rejected')
        return p
    def element(self,typ,low,high,t):
        suffix,lanes=NUMERIC[typ];ctype=C.c_int32 if suffix=='int' else C.c_float
        def pointer(value):
            if value is None:return None
            v=[value] if lanes==1 else value
            if len(v)!=lanes:raise ValueError('Numeric endpoint shape differs')
            return (ctype*lanes)(*v)
        l=pointer(low);h=pointer(high);out=(ctype*lanes)()
        if not getattr(self.lib,'mw_upgrade_blend_'+suffix)(l,h,C.c_float(t),out):raise ValueError('Original numeric blend rejected')
        return out[0] if lanes==1 else list(out)

def blend_required_component(db,lower,upper,fraction,native):
    """Specialization of PUPartNode for its actually observed part schemas."""
    if not 0<fraction<1:raise ValueError('Endpoint fractions require original direct reference selection')
    if lower['class_key']!=upper['class_key']:raise ValueError('Endpoint classes differ')
    if lower['entries'] or upper['entries']:raise ValueError('Optional collection entries need general source Attrib iteration')
    schema=db.classes[upper['class_key']]['fields'];result={};events=[]
    for key,definition in schema.items():
        typ=db.types[definition['type_key']]['name']
        if not definition['flags']&2 or typ not in NUMERIC:
            raise ValueError('Optional or unsupported field needs general source Attrib implementation')
        low=db.field_value(lower,key);high=db.field_value(upper,key)
        if low['type']!=high['type'] or low['type']!=typ:raise ValueError('Required schema/type identity differs')
        array=bool(definition['flags']&1)
        lows=low['value']['values'] if array else [low['value']]
        highs=high['value']['values'] if array else [high['value']]
        count=max(len(lows),len(highs))
        if count>definition['capacity']:raise ValueError('Blended length exceeds original schema capacity')
        values=[native.element(typ,lows[i] if i<len(lows) else None,highs[i] if i<len(highs) else None,fraction) for i in range(count)]
        value=dict(capacity=count,count=count,values=values) if array else values[0]
        field=copy.deepcopy(low)
        field.update(value=value,stream='native-derived',stream_offset=None,file_offset=None,source_sha256=None,original_bytes=None,
            derived=dict(operation='PUPartNode-required-numeric',fraction_bits=struct.pack('>f',fraction).hex(),
                         lower=low,upper=high,logical_count=count))
        result[key]=field;events.append(dict(key=key,type=typ,count=count))
    return result,events

class UpgradeDatabase:
    def __init__(self,base,physical):self.base=base;self.physical=physical;self.overrides={};self.virtual={};self.virtual_fields={}
    def __getattr__(self,name):return getattr(self.base,name)
    def find(self,cls,key):
        cls=vlt_hash(cls) if isinstance(cls,str) else cls;key=vlt_hash(key) if isinstance(key,str) else key
        return self.virtual.get((cls,key)) or self.base.find(cls,key)
    def field_value(self,row,field,inherited=True):
        key=vlt_hash(field) if isinstance(field,str) else field
        if (row['class_key'],row['key']) in self.virtual_fields:
            return copy.deepcopy(self.virtual_fields[row['class_key'],row['key']][key])
        if row['class_key']==self.physical['class_key'] and row['key']==self.physical['key'] and key in self.overrides:
            return copy.deepcopy(self.overrides[key])
        return self.base.field_value(row,key,inherited)
    def fields(self,row,inherited=True):
        result={}
        for key in self.classes[row['class_key']]['fields']:
            try:result[self.label(key)]=self.field_value(row,key,inherited)
            except KeyError:pass
        return result

class PerformanceGraph:
    def __init__(self,attributes,dol,physical_profile,installed_levels):
        raw=Path(attributes).read_bytes();executable=Path(dol).read_bytes()
        if hashlib.sha256(raw).hexdigest()!=ATTR_SHA or hashlib.sha256(executable).hexdigest()!=DOL_SHA256:raise ValueError('Unknown original revision')
        self.base=VehicleAttributes(raw);self.physical=self.base.find('pvehicle',physical_profile)
        self.maps=source_maps(DolImage(executable));self.levels=dict(installed_levels)
        if set(self.levels)!={m['name'] for m in self.maps}:raise ValueError('All seven actual installed levels are required')
        self.db=UpgradeDatabase(self.base,self.physical);self.indices={};self.plan=[];self.native=None
    def __enter__(self):
        self.native=NativeBlend()
        try:
            for m in self.maps:
                level=self.levels[m['name']];r=part_record(self.base,self.physical,m)
                if r is None or type(level) is not int or level<0:raise ValueError('Invalid installed level/source component')
                refs=r['references'];maximum=r['maximum_level'];entry=dict(name=m['name'],installed_level=level,actual_maximum=maximum,source=r)
                if level==0:
                    if not refs[0]['collection_key']:raise ValueError('Stock source component is null')
                    self.indices[m['name']]=0;entry.update(selection='stock',component_key=refs[0]['collection_key'])
                else:
                    p=self.native.plan(level,maximum,len(refs));lo=refs[p.lower];hi=refs[p.upper]
                    if not lo['collection_key'] or not hi['collection_key']:raise ValueError('Source upgrade endpoint is null')
                    entry.update(fraction_bits=struct.pack('>f',p.fraction).hex(),lower_reference=lo,upper_reference=hi)
                    if p.upper_direct:
                        self.indices[m['name']]=p.upper;entry.update(selection='original-direct-upper',component_key=hi['collection_key'])
                    else:
                        low=self.base.find(m['class_key'],lo['collection_key']);high=self.base.find(m['class_key'],hi['collection_key'])
                        fields,events=blend_required_component(self.base,low,high,p.fraction,self.native)
                        identity=f'native-installed/{self.physical["key"]:08x}/{m["name"]}/{level}'
                        key=zlib.crc32(identity.encode()) or 1
                        while (m['class_key'],key) in self.base.collections or (m['class_key'],key) in self.db.virtual:key=(key+1)&0xffffffff or 1
                        row=dict(low,key=key,native_upgrade_identity=identity)
                        for field in fields.values():field['source_collection']=key
                        self.db.virtual[m['class_key'],key]=row;self.db.virtual_fields[m['class_key'],key]=fields
                        field=copy.deepcopy(r['reference_provenance']);replacement=dict(refs[0],collection_key=key,collection_name=identity,runtime_pointer=0)
                        if isinstance(field['value'],dict) and 'values' in field['value']:field['value']['values'][0]=replacement
                        else:field['value']=replacement
                        field.update(stream='native-derived',stream_offset=None,file_offset=None,source_collection=self.physical['key'],source_sha256=None,original_bytes=None,
                                     derived=dict(operation='installed-component-reference',source=r['reference_provenance'],identity=identity))
                        self.db.overrides[m['reference_field']]=field;self.indices[m['name']]=0
                        entry.update(selection='original-interior-required-numeric',component_key=key,native_identity=identity,fields=events)
                self.plan.append(entry)
            return self
        except BaseException:
            self.native.close();self.native=None;raise
    def __exit__(self,*args):
        if self.native:self.native.close();self.native=None
