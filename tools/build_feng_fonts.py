#!/usr/bin/env python3
"""Convert all three supplied original frontend fonts without subsetting.

No artwork is generated. Full original atlases are separate NFR1 resources;
these NFF1 packs preserve every glyph, indexed kerning pair and font-state word.
"""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import zlib
from nfs_tpk import chunks

SOURCES={
    'globala':'980351c79b54ea5f4f4d368a0a4e542b44a74f30c48386c1b60858a4fe5e50e2',
    'frontvm':'6a815221485bca9ea44c16ab9729255f816167606ba4fdd0873e583ecbbdc1c8',
    'frontb':'bc3c7c33d8b2620deaa5506da8c43c7cecd6fa5ea3d3f369d8baf4bbee753920',
}
EXPECTED={'font_mw_body':(237,62,256,256,'globala'),
          'font_mw_title':(231,88,512,512,'frontb'),
          'font_mw_custom_numbers':(11,3,128,64,'frontb')}
HEADER=416

def key(name):
    value=0xffffffff
    for c in name.upper().encode('ascii'):value=(value*33+c)&0xffffffff
    return value

def name_field(data):
    if len(data)!=256 or b'\0' not in data:raise ValueError('Unterminated font name')
    head=data.split(b'\0',1)[0]
    if not head or len(head)>=64:raise ValueError('Invalid bounded font name field')
    return head.decode('ascii')

def inspect_atlas(path,texture_key):
    raw=Path(path).read_bytes()
    if len(raw)<128 or raw[:4]!=b'NFR1':raise ValueError('Missing converted original atlas')
    version,total,checksum,actual,width,height,layout,at,size=struct.unpack_from('<9I',raw,4)
    if version!=1 or total!=len(raw) or checksum!=zlib.crc32(raw[16:]) or actual!=texture_key or layout!=1 or at!=128 or size!=width*height*4 or len(raw)!=at+size:
        raise ValueError('Invalid converted original atlas')
    return {'width':width,'height':height,'source_archive_sha256':raw[48:80].hex(),
            'resource_sha256':hashlib.sha256(raw).hexdigest()}

def convert_font(payload,archive_sha,resource_dir):
    if len(payload)<512+128:raise ValueError('Short original font chunk')
    name=name_field(payload[:256]);texture=name_field(payload[256:512]);f=payload[512:]
    if name not in EXPECTED or texture!=name:raise ValueError('Unexpected supplied font binding')
    if f[:4]!=b'FNTG':raise ValueError('Missing original FNTG header')
    size_word,version,count,flags=struct.unpack_from('>IHHI',f,4)
    center_x,center_y,ascent,descent=struct.unpack_from('bbBB',f,16)
    glyph_at,kern_at,shape=struct.unpack_from('>3I',f,20)
    states=struct.unpack_from('>24I',f,32)
    wanted_count,wanted_kern,width,height,atlas_source=EXPECTED[name]
    if count!=wanted_count or not flags&0x40000 or glyph_at!=128 or kern_at!=128+count*16 or kern_at+4>len(f) or shape:
        raise ValueError('Unsupported original font layout')
    # Indexed GetKern never consults this header count. Observed file stores it
    # little endian, while the actual glyph/Unicode fields are big endian.
    kern_count=struct.unpack_from('<I',f,kern_at)[0]
    if kern_count!=wanted_kern or kern_at+4+kern_count*4>len(f):raise ValueError('Original kerning bounds differ')
    atlas=inspect_atlas(Path(resource_dir)/f'{key(texture):08x}.nfr',key(texture))
    if atlas['width']!=width or atlas['height']!=height or atlas['source_archive_sha256']!=SOURCES[atlas_source]:
        raise ValueError('Original atlas provenance/dimensions differ')
    glyphs=[];kern=[];next_kern=0
    for i in range(count):
        record=struct.unpack_from('>HBBHHbbbBHh',f,glyph_at+i*16)
        unicode,w,h,u,v,advance_y,offset_x,offset_y,n,at,advance_x=record
        if glyphs and unicode<=glyphs[-1]['unicode']:raise ValueError('Duplicate/unsorted original glyph')
        if u+w>width or v+h>height:raise ValueError('Original glyph exceeds atlas')
        if n:
            if at!=next_kern or at>kern_count or n>kern_count-at:raise ValueError('Original kerning segment exceeds table')
            previous=set()
            for j in range(n):
                ch,adjustment,current=struct.unpack_from('>HbB',f,kern_at+4+(at+j)*4)
                if ch in previous or current!=unicode&255:raise ValueError('Duplicate original kerning pair')
                previous.add(ch);kern.append((ch,adjustment,current))
            next_kern+=n
        elif at:raise ValueError('Unexpected nonempty zero-length kerning offset')
        glyphs.append(dict(unicode=unicode,width=w,height=h,u=u,v=v,advance_y=advance_y,
                           offset_x=offset_x,offset_y=offset_y,kern_count=n,kern_index=at,advance_x=advance_x))
    if next_kern!=kern_count:raise ValueError('Unreferenced original kerning records')
    out=bytearray(HEADER+count*16+kern_count*4)
    struct.pack_into('<4s3I',out,0,b'NFF1',1,len(out),0)
    out[16:48]=bytes.fromhex(archive_sha);out[48:80]=hashlib.sha256(payload).digest()
    struct.pack_into('<8I',out,80,key(name),key(texture),count,HEADER,kern_count,HEADER+count*16,width,height)
    # The supplied three fonts do not match any ExtraFontDataTable override;
    # their original constructor uses baseline=0 and leadingScale=1.
    struct.pack_into('<2f3I3i4I',out,112,0.,1.,version,flags,size_word,states[1],center_x,center_y,ascent,descent,HEADER,0)
    out[160:160+len(name)]=name.encode('ascii');out[224:224+len(texture)]=texture.encode('ascii')
    struct.pack_into('<24I',out,288,*states);out[384:416]=bytes.fromhex(atlas['source_archive_sha256'])
    for i,g in enumerate(glyphs):
        struct.pack_into('<HBBHHbbbBHh',out,HEADER+i*16,*(g[k] for k in ('unicode','width','height','u','v','advance_y','offset_x','offset_y','kern_count','kern_index','advance_x')))
    for i,record in enumerate(kern):struct.pack_into('<HbB',out,HEADER+count*16+i*4,*record)
    struct.pack_into('<I',out,12,zlib.crc32(out[16:]))
    provenance={'name':name,'font_key':f'{key(name):08x}','texture_name':texture,'texture_key':f'{key(texture):08x}',
                'metrics_archive_sha256':archive_sha,'metrics_chunk_sha256':hashlib.sha256(payload).hexdigest(),
                'atlas':atlas,'glyph_count':count,'kern_count':kern_count,'source_version':version,'source_flags':flags,
                'source_size_word':size_word,'source_size_word_semantics':'Preserved without interpreting packed/high bits',
                'height_state':states[1],'center':[center_x,center_y],'ascent':ascent,'descent':descent,
                'baseline_offset':0,'leading_scale':1,'font_states_raw':states,'glyphs':glyphs,
                'kerning_records':kern,'uninterpreted_source_trailer_bytes':len(f)-(kern_at+4+kern_count*4)}
    return bytes(out),provenance

def extract(globala,frontvm,resource_dir):
    result={}
    for kind,path in (('globala',globala),('frontvm',frontvm)):
        raw=Path(path).read_bytes();archive_sha=hashlib.sha256(raw).hexdigest()
        if archive_sha!=SOURCES[kind]:raise ValueError('Unexpected supplied original '+kind)
        for chunk,start,end in chunks(raw,0,len(raw)):
            if chunk!=0x30201:continue
            data,provenance=convert_font(raw[start+8:end],archive_sha,resource_dir)
            name=provenance['name']
            if name in result:raise ValueError('Duplicate original font chunk')
            provenance['source_chunk_offset']=start;result[name]=(data,provenance)
    if set(result)!=set(EXPECTED):raise ValueError('Missing supplied original fonts')
    return result

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--globala',type=Path,required=True);p.add_argument('--frontvm',type=Path,required=True)
    p.add_argument('--resources',type=Path,required=True);p.add_argument('--output',type=Path,required=True)
    a=p.parse_args();fonts=extract(a.globala,a.frontvm,a.resources);a.output.mkdir(parents=True,exist_ok=True)
    manifest={'schema':1,'format':'NFF1','fonts':[]}
    for name,(raw,record) in sorted(fonts.items()):
        filename=f'{record["font_key"]}.nff';(a.output/filename).write_bytes(raw)
        manifest['fonts'].append({**record,'file':filename,'bytes':len(raw),'sha256':hashlib.sha256(raw).hexdigest()})
    (a.output/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
    print(json.dumps({'fonts':len(fonts),'glyphs':sum(r['glyph_count'] for _,r in fonts.values()),
                      'kerning_records':sum(r['kern_count'] for _,r in fonts.values()),'output':str(a.output)}))

if __name__=='__main__':main()
