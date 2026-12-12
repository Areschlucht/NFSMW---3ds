#!/usr/bin/env python3
"""Whole original PUPartNode control/field graph with explicit Attrib ownership.

Original constructor branching, type/count comparison, allocation requests and
numeric BlendParts execute unchanged. Typed collection construction, iteration,
lookup and allocation are supplied boundaries. The admitted performance schema
is required numeric layouts only; general optional/unsupported types are refused.
"""
import argparse
import copy
import json
from pathlib import Path
import random
import struct
from map_recovery_contact_reference import OriginalContactReference
from vehicle_upgrade_graph import NativeBlend,blend_required_component
from vehicle_attributes import VehicleAttributes
from vehicle_vlt_hash import vlt_hash
from build_upgrade_parts import source_maps,part_record
from vehicle_dol import DolImage

class Reference(OriginalContactReference):
    def __init__(self,raw):
        super().__init__(raw,None);self.extra_allowed=((0x80221e54,0x80222134),(0x802219a0,0x80221b14),(0x80229fe8,0x8022a288))
    def _hook(self,u,pc,size,user):
        r=self.reg
        def result(value=None):
            if value is not None:u.reg_write(r.UC_PPC_REG_3,value)
            u.reg_write(r.UC_PPC_REG_PC,u.reg_read(r.UC_PPC_REG_LR))
        a=u.reg_read(r.UC_PPC_REG_3);b=u.reg_read(r.UC_PPC_REG_4);c=u.reg_read(r.UC_PPC_REG_5)
        if pc==0x80056970:self.instances[a]=self.refs[b];u.mem_write(a,bytes(20));result(a);return
        if pc==0x80057214:self.instances[a]=self.refs[b];result();return
        if pc==0x8005700c:result(0x12345678);return
        if pc==0x80056e08:
            assert self.instances[a]=='low';self.instances[a]='out';self.cloned=True;result(1);return
        if pc==0x80056d14:
            assert self.instances[b]=='high';self.iterator=a;self.index=0
            u.mem_write(a,struct.pack('>3I',self.keys[0] if self.keys else 0,0,0));result(a);return
        if pc==0x8005412c:
            assert a==self.iterator;self.index+=1;key=self.keys[self.index] if self.index<len(self.keys) else 0
            u.mem_write(a,struct.pack('>I',key));result(bool(key));return
        if pc==0x80056c20:
            endpoint=self.instances[b];self.attributes[a]=(endpoint,c)
            item=self.fields[endpoint].get(c);pointer=self.data[endpoint].get(c,0)
            direct=pointer if item and not item['array'] else 0
            u.mem_write(a,struct.pack('>4I',b,c,0x60008000 if item else 0,direct));result(a);return
        if pc==0x8005865c:
            endpoint,key=self.attributes[a];item=self.fields[endpoint].get(key);result(len(item['values']) if item else 0);return
        if pc==0x80058610:
            endpoint,key=self.attributes[a];item=self.fields[endpoint].get(key);result(vlt_hash(item['type']) if item else 0);return
        if pc==0x80056d7c:
            assert self.instances[a]=='out';source=self.fields['low'].get(b) or self.fields['high'][b]
            item=dict(source,values=[0 if source['type']!='AxlePair' else [0,0] for _ in range(c)])
            self.fields['out'][b]=item;self.allocate('out',b,item);self.added.append((b,c));result(1);return
        if pc==0x80058708:
            endpoint,key=self.attributes[a];item=self.fields[endpoint].get(key)
            result(self.data[endpoint][key]+b*(8 if item['type']=='AxlePair' else 4) if item and b<len(item['values']) else 0);return
        if pc in (0x800584c8,0x80056ab0):result();return
        if pc==0x8005c358:raise ValueError('Unsupported original graph type reached bBreak')
        return super()._hook(u,pc,size,user)
    def allocate(self,endpoint,key,item):
        pointer=self.cursor;self.cursor+=max(16,len(item['values'])*8)+16;assert self.cursor<0x60030000
        fmt='>i' if item['type']=='EA::Reflection::Int32' else '>2f' if item['type']=='AxlePair' else '>f'
        raw=b''.join(struct.pack(fmt,*(value if isinstance(value,list) else [value])) for value in item['values'])
        self.u.mem_write(pointer,raw or bytes(8));self.data[endpoint][key]=pointer
    def graph(self,low,high,t):
        self.pair1={};self.instructions=0;self.cursor=0x60010000;self.instances={};self.attributes={};self.refs={0x60000100:'low',0x60000200:'high'}
        self.fields={'low':copy.deepcopy(low),'high':copy.deepcopy(high),'out':copy.deepcopy(low)}
        self.data={'low':{},'high':{},'out':{}};self.keys=list(high);self.added=[];self.cloned=False
        for endpoint,fields in self.fields.items():
            for key,item in fields.items():self.allocate(endpoint,key,item)
        u=self.u;r=self.reg
        for n,value in ((1,0x7000f000),(3,0x60000300),(4,0x60000100),(5,0x60000200)):u.reg_write(r.UC_PPC_REG_0+n,value)
        self.putfloating(1,t);u.reg_write(r.UC_PPC_REG_LR,0x6000fff0)
        u.emu_start(0x80221e54,0x6000fff0,count=1000000,timeout=1000000)
        if u.reg_read(r.UC_PPC_REG_PC)!=0x6000fff0:raise ValueError('Original constructor budget exceeded')
        selected=self.instances[0x60000300];out={}
        for key,item in self.fields[selected].items():
            fmt='>i' if item['type']=='EA::Reflection::Int32' else '>2f' if item['type']=='AxlePair' else '>f';stride=struct.calcsize(fmt)
            raw=bytes(u.mem_read(self.data[selected][key],stride*len(item['values'])))
            values=[list(struct.unpack_from(fmt,raw,i*stride)) for i in range(len(item['values']))]
            out[key]=dict(item,values=[x[0] if len(x)==1 else x for x in values])
        return out,self.cloned,self.added

def fields(db,row):
    out={}
    for key,definition in db.classes[row['class_key']]['fields'].items():
        f=db.field_value(row,key);array=bool(definition['flags']&1)
        out[key]=dict(type=f['type'],array=array,values=f['value']['values'] if array else [f['value']])
    return out
def bits(item):
    fmt='>i' if item['type']=='EA::Reflection::Int32' else '>2f' if item['type']=='AxlePair' else '>f'
    return b''.join(struct.pack(fmt,*(v if isinstance(v,list) else [v])) for v in item['values'])
def verify(a):
    db=VehicleAttributes(a.attributes.read_bytes());image=DolImage(a.dol.read_bytes());ref=Reference(a.dol.read_bytes());maps=source_maps(image)
    native=NativeBlend();cases=0;field_cases=0;elements=0
    try:
        for key in (0x39dae0f8,0x5a784095,0x79054b53,0x5bff2fb0,0xa6ee7a11):
            physical=db.find('pvehicle',key)
            for m in maps:
                record=part_record(db,physical,m);refs=record['references'];maximum=record['maximum_level']
                if maximum<=0 or len(refs)<=1:continue
                for level in range(1,maximum+1):
                    p=native.plan(level,maximum,len(refs));lo=refs[p.lower];hi=refs[p.upper]
                    if not lo['collection_key'] or not hi['collection_key']:continue
                    lower=db.find(m['class_key'],lo['collection_key']);upper=db.find(m['class_key'],hi['collection_key'])
                    low=fields(db,lower);high=fields(db,upper);expected,cloned,added=ref.graph(low,high,p.fraction)
                    if p.upper_direct:actual=high;assert not cloned and not added
                    else:
                        graph,_=blend_required_component(db,lower,upper,p.fraction,native);actual={}
                        for k,f in graph.items():
                            array=bool(db.classes[upper['class_key']]['fields'][k]['flags']&1)
                            actual[k]=dict(type=f['type'],array=array,values=f['value']['values'] if array else [f['value']])
                        assert cloned and added==[(k,max(len(low[k]['values']),len(high[k]['values']))) for k in high if max(len(low[k]['values']),len(high[k]['values']))]
                    assert set(actual)==set(expected)
                    for k in actual:
                        if bits(actual[k])!=bits(expected[k]):raise AssertionError((hex(key),m['name'],level,hex(k),bits(actual[k]).hex(),bits(expected[k]).hex()))
                        field_cases+=1;elements+=len(actual[k]['values'])
                    cases+=1
        return dict(whole_original_part_constructor_cases=cases,field_cases=field_cases,elements=elements,mismatches=0,
            limits=['Source Attrib construction/iterator/lookup/allocation supplied as explicit required-numeric schema ownership boundaries',
                    'Original PUPartNode branch/type/count/Add request and all BlendParts execute unchanged',
                    'Generated mutable collection identity is native, not source runtime GenerateUniqueKey parity',
                    'General optional/unsupported component schemas are rejected; original actual seven performance schemas satisfy this specialization'])
    finally:native.close()
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for name in ('attributes','dol','output'):p.add_argument('--'+name,type=Path,required=True)
    a=p.parse_args();report=verify(a);a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
