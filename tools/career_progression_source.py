#!/usr/bin/env python3
"""Export exact career-bin lists and check original rival-condition Lua.

Original game data and decoded Lua stay private. No native game code executes.
This is not a full career/stategraph interpreter or a bounty/milestone producer.
"""
import argparse
import hashlib
import itertools
import json
from pathlib import Path
import struct
import zlib

GAMEPLAY_SHA='7ac98113d931cd90c68dbdb8e6ba94c643eef85a9af076a5f2e71ac4072d9ab6'
ATTR_SHA='5b69c44ffcfc7013a3f24900b33617002b1f68f2484a9108daa5bfe5d72ad20c'
DOL_SHA='33c5eae699f871beac059b6932475cad5e9f610bb2b2298e046d043757b94166'
ROOT=Path(__file__).resolve().parents[1]


def digest(raw):return hashlib.sha256(raw).hexdigest()

def verify_script_payloads(scripts,gameplay):
    from build_opening_career import Lua50
    from frontend_flow_inventory import frontend_jdlz
    names={'stategraph_race_bin_check_rival_handler_stateenter',
           'stategraph_race_bin_unlock_races_handler_stateenter'}
    selected=[row for row in scripts if row['name'] in names]
    if len(selected)!=len(names):raise ValueError('Missing/duplicate original scripts')
    for row in selected:
        start,size=row['compressed_offset'],row['compressed_bytes']
        if row['source_sha256']!=GAMEPLAY_SHA or start<0 or size<=0 or start+size>len(gameplay):raise ValueError('Script source bounds/identity')
        encoded=gameplay[start:start+size]
        if digest(encoded)!=row['compressed_sha256']:raise ValueError('Original script payload differs')
        if encoded[:4]==b'JDLZ':decoded,trailer=frontend_jdlz(encoded)
        elif encoded[:4]==b'HUFF':
            from nfs_huff_reference import decode
            decoded=decode(encoded,row['decoded_bytes']);trailer=b''
        else:raise ValueError('Unsupported script envelope')
        if len(decoded)!=row['decoded_bytes'] or digest(decoded)!=row['decoded_sha256'] or trailer.hex()!=row['unused_jdlz_trailer_hex'] or Lua50(decoded).root!=row['prototype']:raise ValueError('Decoded original instructions differ')
def field(fields,key):return fields.get(key,fields.get('0x%08x'%key) if isinstance(key,int) else None)
def scalar(fields,key):
    f=field(fields,key)
    if f is None:raise ValueError('Missing scalar '+str(key))
    v=f['value'];raw=bytes.fromhex(f['original_bytes'])
    if isinstance(v,bool):expected=struct.pack('>I',int(v))
    elif isinstance(v,int):expected=struct.pack('>i',v)
    elif isinstance(v,float):expected=struct.pack('>f',v)
    else:raise ValueError('Unexpected scalar type')
    if raw!=expected:raise ValueError('Scalar original-byte mismatch')
    return v

def refs(f):
    from race_story_export import keys
    return list(keys(f)) if f else []


def run_lua(p,args,env):
    """Bounded observed Lua5.0 subset. Fails on any unimplemented instruction.

    Distinct implementation to inspect original source instruction/control order,
    not a reimplementation of the native helper's threshold predicate.
    """
    r=[None]*256;r[:len(args)]=args;c=p['constants'];pc=0
    def rk(x):return c[x-250] if x>=250 else r[x]
    def truth(x):return x is not None and x is not False
    for _ in range(10000):
        if not 0<=pc<len(p['instructions']):raise ValueError('Lua PC escaped')
        w=p['instructions'][pc];pc+=1
        op,a,b,d=w&63,w>>24,(w>>15)&511,(w>>6)&511
        bx=(w>>6)&262143
        if op==0:r[a]=r[b]
        elif op==1:r[a]=c[bx]
        elif op==2:r[a]=bool(b);pc+=bool(d)
        elif op==3:
            for i in range(a,b+1):r[i]=None
        elif op==5:r[a]=env.get(c[bx])
        elif op==6:
            if not isinstance(r[b],dict):raise ValueError('Lua table fixture missing')
            r[a]=r[b].get(rk(d))
        elif op==9:r[a][rk(b)]=rk(d)
        elif op==11:
            if not isinstance(r[b],dict):raise ValueError('Lua method table fixture missing')
            r[a+1]=r[b];r[a]=r[b].get(rk(d))
        elif op==12:r[a]=rk(b)+rk(d)
        elif op==13:r[a]=rk(b)-rk(d)
        elif op==19:r[a]=''.join(str(r[i]) for i in range(b,d+1))
        elif op==20:pc+=bx-131071
        elif op in (21,22,23):
            left,right=rk(b),rk(d)
            v=left==right if op==21 else left<right if op==22 else left<=right
            pc+=v!=bool(a)
        elif op==24:
            if truth(r[b])==bool(d):r[a]=r[b]
            else:pc+=1
        elif op==25:
            if not callable(r[a]) or not b or d not in (1,2):raise ValueError('Lua call fixture')
            value=r[a](*r[a+1:a+b])
            if d==2:r[a]=value
        elif op==27:
            if b!=1:raise ValueError('Lua return shape')
            return
        elif op==28:
            r[a]+=r[a+2]
            if (r[a]<=r[a+1] if r[a+2]>0 else r[a]>=r[a+1]):pc+=bx-131071
        else:raise ValueError('Unsupported Lua opcode '+str(op))
    raise ValueError('Lua budget exceeded')


def load_rows(gameplay,attributes,dol):
    from gameplay_packages import GameplayPackages,dol_labels
    from vehicle_attributes import VehicleAttributes
    labels=dol_labels(dol);base=VehicleAttributes(attributes,labels=labels)
    gp=GameplayPackages(gameplay,base,labels);rows={}
    for db in gp.databases.values():
        for (_,key),row in db.collections.items():
            if key in rows:raise ValueError('Duplicate source collection')
            rows[key]={'key':key,'name':db.label(key),'fields':db.fields(row)}
    return rows


def export(catalog,rows,scripts):
    from vehicle_vlt_hash import vlt_hash
    def h(name):return vlt_hash(name)
    bins=[];evidence=[]
    for source in catalog['bin_definitions']:
        original=rows[int(source['key'],16)]
        if original['name']!=source['name']:raise ValueError('Catalog bin name/source differs')
        f=original['fields'];index=scalar(f,h('BinIndex'))
        if index not in range(1,17):raise ValueError('Invalid source bin')
        b={'key':int(source['key'],16),'index':index,
           'required_wins':scalar(f,h('RequiredRacesWon')),
           'required_challenges':scalar(f,h('RequiredChallenges')),
           'required_bounty':scalar(f,h('RequiredBounty')),
           'world':refs(field(f,h('WorldRaces'))),'boss':refs(field(f,h('BossRaces'))),'initial':[]}
        # Original unlock_races resolves the named engage member; retain source
        # RaceTriggers ordering, which can differ from folder Children order.
        engages=[r for r in rows.values() if r['name']==source['name']+'/engage']
        if len(engages)>1:raise ValueError('Ambiguous engage')
        trigger_views=[]
        for engage in engages:
            for trigger_key in refs(field(engage['fields'],h('RaceTriggers'))):
                trigger=rows[trigger_key];tf=trigger['fields']
                initial=scalar(tf,h('InitiallyUnlocked'))
                target=refs(field(tf,h('TargetActivity')))
                if len(target)!=1 or target[0] not in rows:raise ValueError('Invalid trigger target')
                if initial:b['initial'].append(target[0])
                trigger_views.append({'trigger_key':trigger_key,'target':target[0],
                    'initial':initial,'initial_source':field(tf,h('InitiallyUnlocked')),
                    'target_source':field(tf,h('TargetActivity'))})
        for name in ('world','boss','initial'):
            if len(b[name])!=len(set(b[name])):raise ValueError('Duplicate source event in '+name)
            for key in b[name]:
                if key not in rows:raise ValueError('Unresolved race')
        evidence.append({'bin':index,'source':source,'triggers':trigger_views})
        bins.append(b)
    bins.sort(key=lambda x:x['index'])
    if [x['index'] for x in bins]!=list(range(1,17)):raise ValueError('Incomplete bins')
    native=[];bin_bytes=bytearray()
    for b in bins:
        lists=[]
        for name in ('world','boss','initial'):
            lists.extend([len(native),len(b[name])])
            for key in b[name]:
                reward=scalar(rows[key]['fields'],h('CashValue'))
                if reward<0 or int(reward)!=reward or reward>0xffffffff:raise ValueError('Unsupported source prize')
                native.append((key,int(reward)))
        bin_bytes+=struct.pack('<12I',b['key'],b['index'],b['required_wins'],b['required_challenges'],b['required_bounty'],*lists,0)
    payload=bytes(bin_bytes)+b''.join(struct.pack('<2I',*r) for r in native)
    out=bytearray(128)+payload;struct.pack_into('<4s7I',out,0,b'NCP1',1,len(out),0,16,len(native),48,8)
    out[32:128]=bytes.fromhex(GAMEPLAY_SHA+ATTR_SHA+DOL_SHA)
    struct.pack_into('<I',out,12,zlib.crc32(out[16:]))
    by_name={s['name']:s['prototype']['children'][0] for s in scripts}
    verify=verify_scripts(bins,evidence,by_name)
    return bytes(out),{'bins':bins,'evidence':evidence,'verification':verify}


def verify_scripts(bins,evidence,script):
    checks=0;initial_checks=0
    # Execute original unlock_races function including original numeric FORLOOP.
    for b,ev in zip(bins,sorted(evidence,key=lambda x:x['bin'])):
        unlocked=[];states=[];ctx={}
        triggers={'Count':len(ev['triggers'])}
        for i,t in enumerate(ev['triggers'],1):triggers[float(i)]={'InitiallyUnlocked':t['initial'],'TargetActivity':t['target']}
        definition={'WorldRaces':{'Count':len(b['world'])},'BossRaces':{'Count':len(b['boss'])},'engage':{'RaceTriggers':triggers}}
        env={'Debug':{'Print':lambda *x:None},'Game':{'UnlockRace':unlocked.append},'ChangeState':states.append}
        run_lua(script['stategraph_race_bin_unlock_races_handler_stateenter'],[definition,{},ctx],env)
        if unlocked!=b['initial'] or states!=['introduce_rival']:raise ValueError('Source initial unlock execution differs')
        if ctx['NumWorldRaces']!=len(b['world']) or ctx['NumRivalRaces']!=len(b['boss']):raise ValueError('Source counters differ')
        initial_checks+=1
        # Test each threshold below/equal/above, including zero floors.
        requirements=(b['required_wins'],b['required_challenges'],b['required_bounty'])
        for wins,challenges,bounty in itertools.product(*[sorted({max(0,x-1),x,x+1}) for x in requirements]):
            states=[];calls=[];ctx={}
            def get_wins(index):calls.append(('wins',index));return wins
            def get_challenges(index):calls.append(('challenges',index));return challenges
            env={'Bin':{'GetNumRacesWon':get_wins,'GetNumChallengesPassed':get_challenges},'Game':{'GetPlayerBounty':lambda:bounty},'Debug':{'Print':lambda *x:None},'ChangeState':states.append}
            definition={'BinIndex':b['index'],'RequiredRacesWon':requirements[0],'RequiredChallenges':requirements[1],'RequiredBounty':requirements[2]}
            run_lua(script['stategraph_race_bin_check_rival_handler_stateenter'],[definition,{},ctx],env)
            want='rival_unlocked' if wins>=requirements[0] and challenges>=requirements[1] and bounty>=requirements[2] else 'rival_locked'
            if states!=[want] or calls!=[('wins',b['index']),('challenges',b['index'])]:raise ValueError('Source rival execution differs')
            checks+=1
    return {'original_lua_rival_cases':checks,'original_lua_initial_enumerations':initial_checks,'mismatches':0}


def main():
    p=argparse.ArgumentParser();p.add_argument('--catalog',type=Path,required=True);p.add_argument('--gameplay',type=Path,required=True);p.add_argument('--attributes',type=Path,required=True);p.add_argument('--dol',type=Path,required=True);p.add_argument('--scripts',type=Path,required=True);p.add_argument('--output',type=Path,required=True);a=p.parse_args()
    gameplay,attributes,dol=a.gameplay.read_bytes(),a.attributes.read_bytes(),a.dol.read_bytes()
    if (digest(gameplay),digest(attributes),digest(dol))!=(GAMEPLAY_SHA,ATTR_SHA,DOL_SHA):raise ValueError('Source identity mismatch')
    catalog=json.loads(a.catalog.read_text());scripts=json.loads(a.scripts.read_text())
    verify_script_payloads(scripts,gameplay)
    if catalog['summary']['source_sha256']!={'gameplay':GAMEPLAY_SHA,'attributes':ATTR_SHA,'dol':DOL_SHA}:raise ValueError('Catalog identity mismatch')
    raw,report=export(catalog,load_rows(gameplay,attributes,dol),scripts)
    a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_bytes(raw)
    report.update(bytes=len(raw),sha256=digest(raw),source_sha256={'gameplay':GAMEPLAY_SHA,'attributes':ATTR_SHA,'dol':DOL_SHA})
    a.output.with_suffix('.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps({'output':str(a.output),'bytes':len(raw),**report['verification']}))
if __name__=='__main__':main()
