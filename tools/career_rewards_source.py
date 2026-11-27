#!/usr/bin/env python3
"""Export source marker AwardArray and exact rival preset data, never a mock reward.

Generated NRP and full evidence stay private. Source field and executable tables
are checked before original numeric selection consumes the bounded packet.
"""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import zlib
from career_progression_source import GAMEPLAY_SHA,ATTR_SHA,DOL_SHA,scalar,refs,field
from material_recovery_presets import report as preset_report
from vehicle_dol import DolImage
from gameplay_activation_recovery import bhash
from gameplay_packages import dol_labels
from vehicle_attributes import VehicleAttributes
from vehicle_vlt_hash import vlt_hash
PRESETS_SHA='da02353de70dea3a8a51d6231e4efde15ab8c5c72eed6119a49bc9dad20b770b'

def digest(raw):return hashlib.sha256(raw).hexdigest()
def check_fields(rows,gameplay,attributes):
 for row in rows:
  for f in row['fields'].values():
   raw=bytes.fromhex(f['original_bytes']);source=f['source_sha256'];at=f['file_offset']
   data=gameplay if source==GAMEPLAY_SHA else attributes if source==ATTR_SHA else None
   if data is None or at<0 or at+len(raw)>len(data) or data[at:at+len(raw)]!=raw:raise ValueError('Reward field source bytes differ')

def export(catalog,reward_rows,gameplay,attributes,dol,bundle):
 if (digest(gameplay),digest(attributes),digest(dol),digest(bundle))!=(GAMEPLAY_SHA,ATTR_SHA,DOL_SHA,PRESETS_SHA):raise ValueError('Unexpected original source set')
 check_fields(reward_rows,gameplay,attributes)
 im=DolImage(dol);conversion=[]
 for i in range(21):
  typ,sub,kind=struct.unpack('>3I',im.read(0x8041ce90+i*12,12))
  conversion.append((im.c_string(typ).lower(),im.c_string(sub).lower() if sub else None,kind))
 categories=struct.unpack('>4I',im.read(0x803c7f64,16));info={}
 for i in range(21):
  kind,icon,category,name,catname,blurb,catblurb=struct.unpack('>7I',im.read(0x80439240+i*28,28));info[kind]={'type':kind,'icon':icon,'category':category,'name':name}
 presets=preset_report(bundle,im);cars={r['preset_name']:r for r in presets['records']};definitions={r['key']:r for r in catalog['race_definition_candidates']};rows_by_key={r['key']:r for r in reward_rows};records=[];evidence=[]
 attributes_db=VehicleAttributes(attributes,labels=dol_labels(dol))
 upgrade_order=('tires','brakes','chassis','transmission','engine','induction','nos')
 for bin in range(2,16):
  bin_source=next(r for r in catalog['bin_definitions'] if r['name']==f'race_bin_{bin:02}')
  bosskeys=refs(bin_source['fields']['0xd5a174aa'])
  finals=[definitions[f'{key:08x}'] for key in bosskeys if '0x50104d90' in definitions[f'{key:08x}']['fields']]
  if len(finals)!=1:raise ValueError('Ambiguous/missing source marker race')
  final=finals[0];award_field=final['fields']['0x50104d90'];marker_field=final['fields']['0xf2fe50d7']
  check_fields([final],gameplay,attributes)
  if scalar(final['fields'],'0xf2fe50d7') is not True:raise ValueError('Source marker race flag false')
  keys=refs(award_field)
  if len(keys)!=6 or len(set(keys))!=6:raise ValueError('Source must contain six distinct award records')
  markers=[];card_evidence=[]
  for key in keys:
   source=rows_by_key[key];f=source['fields'];typ=field(f,'0x06a077d5')['value'];sub=field(f,'0x3c2fdaab')
   if not isinstance(typ,str) or (sub and not isinstance(sub['value'],str)):raise ValueError('Source marker labels malformed')
   sub=sub['value'] if sub else ''
   types=[n for t,s,n in conversion if typ.lower()==t and (s is None or sub.lower()==s)]
   if len(types)!=1:raise ValueError('Source marker conversion unresolved')
   kind=types[0];value=0
   if kind==18:value=bhash(f'BL{bin}')
   if kind==19:
    value=scalar(f,'0xab0179f4')
    if not isinstance(value,(int,float)) or value<0 or int(value)!=value or value>=0x80000000:raise ValueError('Unsupported cash fctiwz')
    value=int(value)
   t=info[kind];markers.append((key,kind,value,t['category'],t['icon'],t['name']));card_evidence.append(source)
  if sum(m[3]==categories[0] for m in markers)!=3:raise ValueError('Expected three original mystery markers')
  name=f'BL{bin}';car=cars[name];at=car['file_offset'];rawcar=bundle[at:at+656]
  if digest(rawcar)!=car['record_sha256']:raise ValueError('Preset source bytes differ')
  model=car['model_name'].encode();preset=car['preset_name'].encode()
  if not 0<len(model)<32 or not 0<len(preset)<32:raise ValueError('Preset name bounds')
  fe,vehicle,flags,level=struct.unpack_from('<QQII',rawcar,72)
  parts=struct.unpack_from('<139I',rawcar,96)
  presetride=attributes_db.collections[(vlt_hash('presetride'),vlt_hash(name.lower()))]
  upgrade_fields=attributes_db.fields(presetride)
  upgrade_levels=[scalar(upgrade_fields,field_name) for field_name in upgrade_order]
  if any(not isinstance(value,int) or not 0<=value<=255 for value in upgrade_levels):raise ValueError('Preset upgrade scalar bounds')
  record=bytearray(832);struct.pack_into('<4I',record,0,bin,int(final['key'],16),bhash(name),6);record[16:16+len(model)]=model;record[48:48+len(preset)]=preset
  struct.pack_into('<QQII139I',record,80,fe,vehicle,flags,level,*parts)
  for i,m in enumerate(markers):struct.pack_into('<6I',record,660+i*24,*m)
  struct.pack_into('<7I',record,804,*upgrade_levels)
  records.append(bytes(record));evidence.append({'bin':bin,'event':final['key'],'event_name':final['name'],'award_source':award_field,'marker_race_source':marker_field,'cards':card_evidence,'preset':car,'presetride':upgrade_fields,'upgrade_order':upgrade_order})
 raw=bytearray(192)+b''.join(records);struct.pack_into('<4s7I',raw,0,b'NRP1',1,len(raw),0,14,832,6,139);raw[32:160]=bytes.fromhex(GAMEPLAY_SHA+ATTR_SHA+DOL_SHA+PRESETS_SHA);struct.pack_into('<4I',raw,160,*categories);struct.pack_into('<I',raw,12,zlib.crc32(raw[16:]))
 return bytes(raw),{'schema':1,'source_sha256':{'gameplay':GAMEPLAY_SHA,'attributes':ATTR_SHA,'dol':DOL_SHA,'presets':PRESETS_SHA},'bins':14,'cards':84,'record_bytes':832,'data_bytes':len(raw),'sha256':digest(raw),'conversion_table':conversion,'category_order':categories,'evidence':evidence,'limits':['First-time career win of actual final marker event only','Generated data is not reward ownership or a full marker UI','Preset upgrade/part application and owned-car creation are actual external consumers','Bin1 ending has no generic six-card source offer']}

def main():
 p=argparse.ArgumentParser()
 for name in ['catalog','rows','gameplay','attributes','dol','presets','output']:p.add_argument('--'+name,type=Path,required=True)
 a=p.parse_args();raw,report=export(json.loads(a.catalog.read_text()),json.loads(a.rows.read_text()),a.gameplay.read_bytes(),a.attributes.read_bytes(),a.dol.read_bytes(),a.presets.read_bytes())
 a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_bytes(raw);a.output.with_suffix('.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:report[k] for k in ['bins','cards','data_bytes','sha256']}))
if __name__=='__main__':main()
