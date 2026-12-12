#!/usr/bin/env python3
"""Generate source runtime profiles for stock/direct-maximum endpoints only.

Unlike the existing explicit analysis exporters, input levels are installed
performance levels. Interior levels are refused because source Attrib graph
construction/iteration is not yet implemented. No approximation is substituted.
"""
import argparse
import hashlib
import json
from pathlib import Path
from build_upgrade_parts import source_maps,part_record
from vehicle_attributes import VehicleAttributes
from vehicle_dol import DolImage
from vehicle_ppc_reference import DOL_SHA256
from vehicle_verify_original import ATTR_SHA

def resolve_indices(db,image,physical,levels):
    indices={};plan=[];maps=source_maps(image)
    if set(levels)!={m['name'] for m in maps}:raise ValueError('All seven actual installed levels are required')
    for m in maps:
        r=part_record(db,physical,m);level=levels[m['name']]
        if r is None or not isinstance(level,int) or level<0:raise ValueError('Invalid installed level/source component')
        maximum=r['maximum_level'];refs=r['references']
        if level==0:index=0
        elif maximum>0 and level==maximum and len(refs)>1:index=2 if len(refs)==3 else 1
        elif 0<level<maximum:raise ValueError('Interior installed level requires complete original Attrib graph; no profile generated')
        else:raise ValueError('Installed level exceeds actual source component maximum')
        if not refs[index]['collection_key']:raise ValueError('Selected original endpoint is null')
        indices[m['name']]=index
        plan.append(dict(source_type=m['source_type'],name=m['name'],installed_level=level,
            actual_maximum=maximum,selected_reference_index=index,selected_reference=refs[index],
            selection='stock' if level==0 else 'original-direct-upper',source=r))
    return indices,plan

def export(a):
    attr=a.attributes.read_bytes();dol=a.dol.read_bytes()
    if hashlib.sha256(attr).hexdigest()!=ATTR_SHA or hashlib.sha256(dol).hexdigest()!=DOL_SHA256:raise ValueError('Unknown original revision')
    db=VehicleAttributes(attr);physical=db.find('pvehicle',a.profile)
    indices,plan=resolve_indices(db,DolImage(dol),physical,{name:getattr(a,name+'_level') for name in ('tires','brakes','chassis','transmission','engine','induction','nos')})
    from build_vehicle_runtime import export as runtime_export
    data,report=runtime_export(a.attributes,a.dol,a.body_report,a.bundle,a.profile,indices)
    report['installed_endpoint_plan']=plan
    report['runtime_gates'].extend(['Only stock/direct-maximum source endpoints; no interior Attrib graph',
        'Live source owner admission, complete installed-part save/economy transaction and on-hardware driving remain required'])
    return data,report

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for name in ('attributes','dol','body-report','bundle','output'):p.add_argument('--'+name,type=Path,required=True)
    p.add_argument('--profile',required=True)
    for name in ('tires','brakes','chassis','transmission','engine','induction','nos'):p.add_argument('--'+name+'-level',type=int,required=True)
    a=p.parse_args();data,report=export(a);a.output.parent.mkdir(parents=True,exist_ok=True)
    if a.output.exists() and a.output.read_bytes()!=data:raise ValueError('Existing endpoint runtime differs')
    a.output.write_bytes(data);a.output.with_suffix('.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(dict(profile=a.profile,bytes=len(data),sha256=report['sha256'])))
