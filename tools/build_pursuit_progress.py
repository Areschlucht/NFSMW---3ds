#!/usr/bin/env python3
"""Export original milestone types/goals/speedtraps for native pursuit progress."""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import zlib
from career_progression_source import load_rows
from gameplay_packages import dol_labels
from vehicle_attributes import VehicleAttributes
from vehicle_vlt_hash import vlt_hash

GAMEPLAY='7ac98113d931cd90c68dbdb8e6ba94c643eef85a9af076a5f2e71ac4072d9ab6'
ATTR='5b69c44ffcfc7013a3f24900b33617002b1f68f2484a9108daa5bfe5d72ad20c'
DOL='33c5eae699f871beac059b6932475cad5e9f610bb2b2298e046d043757b94166'
def field(fields,key):return fields.get(key,fields.get('0x%08x'%key) if isinstance(key,int) else None)
def value(fields,key,default=None):
    f=field(fields,key)
    if f is None:return default
    v=f['value'];raw=bytes.fromhex(f['original_bytes'])
    if isinstance(v,bool):expected=struct.pack('>I',int(v))
    elif isinstance(v,int):expected=struct.pack('>i',v)
    elif isinstance(v,float):expected=struct.pack('>f',v)
    elif isinstance(v,list):expected=struct.pack('>'+str(len(v))+'f',*v)
    else:return v
    if raw!=expected:raise ValueError('Source numeric bytes differ')
    return v
def build(rows,types,cops,levels):
    trows=[];mrows=[];srows=[];type_flags={};evidence={'types':[],'milestones':[],'speedtraps':[]}
    for row in sorted(types,key=lambda x:x['key']):
        f=row['fields'];key=row['key'];comparison=value(f,0x16df392a)
        if comparison not in (1,2,3):raise ValueError('Unsupported source comparison')
        if vlt_hash(row['name'])!=key:raise ValueError('Original type name hash differs')
        flags=int(comparison!=2)|int(bool(value(f,0xab4a196f,False)))*2
        type_flags[key]=flags;trows.append(struct.pack('<4I',key,flags,0,0))
        evidence['types'].append({'key':f'{key:08x}','name':row['name'],'comparison':comparison,'flags':flags})
    for row in sorted(rows,key=lambda x:x['key']):
        f=row['fields'];bin=value(f,0x6ce23062,0)
        if bin not in range(1,16):continue
        if row['name'].startswith('milestones/') and field(f,'MilestoneName') and field(f,0x8445af47):
            type_name=value(f,'MilestoneName');type_key=vlt_hash(type_name)
            if type_key not in type_flags:raise ValueError('Missing source milestone type')
            goal=value(f,0x8445af47);bounty=value(f,0x8e1904c7)
            if not isinstance(goal,(int,float)) or not isinstance(bounty,int) or bounty<0:raise ValueError('Invalid source goal')
            flags=type_flags[type_key]&1
            mrows.append(struct.pack('<4If3I',row['key'],type_key,bin,flags,goal,bounty,0,0))
            evidence['milestones'].append({'key':f'{row["key"]:08x}','name':row['name'],'type':type_name,'bin':bin,'goal':goal,'flags':flags,'bounty':bounty,
                'goal_source':field(f,0x8445af47),'bounty_source':field(f,0x8e1904c7)})
        elif row['name'].startswith('speedtraps/') and field(f,0xc3710777):
            speed=value(f,0xc3710777);bounty=value(f,0x8e1904c7);position=value(f,'Position');radius=value(f,'Radius')
            trigger=value(f,0x52dc742c,{'raw_hex':'00000000'});trigger=int(trigger['raw_hex'],16)
            if not isinstance(speed,(float,int)) or speed<=0 or not isinstance(position,list) or len(position)!=3 or radius<=0:raise ValueError('Invalid source speedtrap')
            srows.append(struct.pack('<3I5f4I',row['key'],bin,bounty,speed,*position,radius,trigger,0,0,0))
            evidence['speedtraps'].append({'key':f'{row["key"]:08x}','name':row['name'],'bin':bin,'speed_kmh':speed,'bounty':bounty,'position':position,'radius':radius,
                'speed_source':field(f,0xc3710777),'bounty_source':field(f,0x8e1904c7)})
    if not trows or len(trows)>32 or len(mrows)>128 or len(srows)>128:raise ValueError('Native source capacity exceeded')
    crows=[];lrows=[]
    evidence['cop_profiles']=[];evidence['pursuit_levels']=[]
    for row in sorted(cops,key=lambda x:x['key']):
        f=row['fields'];r=field(f,0xc07c8040)
        if not r:raise ValueError('Missing source cop rep profile')
        array=r['value'];values=array['values'];raw=bytes.fromhex(r['original_bytes']);capacity,count,size,flags=struct.unpack_from('>4H',raw)
        if not 0<count<=10 or count!=len(values) or size!=4 or capacity<count or len(raw)!=8+capacity*4 or list(struct.unpack_from('>'+str(count)+'i',raw,8))!=values or any(v<0 for v in values):raise ValueError('Original cop rep array differs')
        crows.append(struct.pack('<12I',row['key'],count,*values,*([0]*(10-count))))
        evidence['cop_profiles'].append({'key':f'{row["key"]:08x}','name':row['name'],'points':values,'source':r})
    for row in sorted(levels,key=lambda x:x['key']):
        f=row['fields'];timer=value(f,0xbef78612);rep=value(f,0x1e2a1051)
        if not isinstance(timer,(int,float)) or timer<0 or not isinstance(rep,int) or rep<0:raise ValueError('Invalid source pursuit level')
        lrows.append(struct.pack('<IfII',row['key'],timer,rep,0))
        evidence['pursuit_levels'].append({'key':f'{row["key"]:08x}','bonus_window':timer,'rep_per_minute':rep,'timer_source':field(f,0xbef78612),'rep_source':field(f,0x1e2a1051)})
    header=bytearray(160);a=160;b=a+len(trows)*16;c=b+len(mrows)*32;d=c+len(srows)*48;e=d+len(crows)*48
    payload=b''.join(trows+mrows+srows+crows+lrows)
    struct.pack_into('<4s9I',header,0,b'NPM1',2,160+len(payload),0,len(trows),len(mrows),len(srows),a,b,c)
    struct.pack_into('<4I',header,40,len(crows),d,len(lrows),e)
    header[64:96]=bytes.fromhex(GAMEPLAY);header[96:128]=bytes.fromhex(ATTR);header[128:160]=bytes.fromhex(DOL)
    result=header+payload;struct.pack_into('<I',result,12,zlib.crc32(result[16:]))
    return bytes(result),{'schema':1,'bytes':len(result),'sha256':hashlib.sha256(result).hexdigest(),'source_sha256':{'gameplay':GAMEPLAY,'attributes':ATTR,'dol':DOL},**evidence,
        'limits':['Actual collision/pursuit/trigger admission remains external; no damage/proximity awards invented',
        'Source ordinary GMilestone and speedtrap records only; challenge-series Lua rules remain separate']}
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for name in ('gameplay','attributes','dol','output','report'):p.add_argument('--'+name,type=Path,required=True)
    p.add_argument('--verified-rows',type=Path,help='Optional previously decoded private rows from the same source data')
    a=p.parse_args();gameplay=a.gameplay.read_bytes();attributes=a.attributes.read_bytes();dol=a.dol.read_bytes()
    if [hashlib.sha256(x).hexdigest() for x in (gameplay,attributes,dol)]!=[GAMEPLAY,ATTR,DOL]:raise ValueError('Unexpected private source revision')
    rows=json.loads(a.verified_rows.read_text()) if a.verified_rows else list(load_rows(gameplay,attributes,dol).values())
    db=VehicleAttributes(attributes,labels=dol_labels(dol));types=[];cops=[];levels=[]
    for (cls,key),row in db.collections.items():
        if cls==0xe4c3d904:types.append({'key':key,'name':db.label(key),'fields':db.fields(row)})
        if cls==0x22515733 and db.label(key).startswith('cop'):cops.append({'key':key,'name':db.label(key),'fields':db.fields(row)})
        if cls==0x551e22b3:levels.append({'key':key,'fields':db.fields(row)})
    data,report=build(rows,types,cops,levels)
    if a.output.exists() and a.output.read_bytes()!=data:raise ValueError('Existing pack differs')
    a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_bytes(data)
    a.report.parent.mkdir(parents=True,exist_ok=True);a.report.write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps({k:report[k] for k in ('bytes','sha256')}|{'types':len(report['types']),'milestones':len(report['milestones']),'speedtraps':len(report['speedtraps'])}))
