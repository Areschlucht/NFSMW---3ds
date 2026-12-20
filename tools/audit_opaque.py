"""USA disc metadata pass for the 140 unresolved catalog_nested entries."""
import csv
import hashlib
import math
from pathlib import Path
import re
import struct
import sys
from collections import Counter

from catalog_disc import check, write, name_hash
from nfs_jdlz import decompress
from race_display_text import language_entries


def integer(data, at, size=4, order='little'):
    check(0 <= at and at+size <= len(data), at)
    return int.from_bytes(data[at:at+size], order)


def names_from_dol(dol, keys):
    result = {}
    def add(name):
        key = f'{name_hash(name):08x}'
        if key in keys:
            result[key] = name
    for raw in set(re.findall(rb'[A-Za-z0-9_]{2,45}', dol)):
        token = raw.decode().upper()
        for fmt in (r'CREDITS\{}.TXT', r'MEMCARD\LOCALE_{}.LOC',
                    r'SOUND\FXEDIT\{}.FX', r'SUBTITLES\{}', r'SOUND\NISREVDATA\{}.BIN'):
            add(fmt.format(token))
    for name in (r'CREDITS\NA_ENGLISH.TXT', r'CREDITS\UK_ENGLISH.TXT',
                 r'FRONTEND\CODEOVERLAYRELEASE.BIN', r'GLOBAL\GAMEPLAY.LZC'):
        add(name)
    return result


def audio_groups(bank, index, key):
    """Match the BE group table to its embedded BIG copies and LE stream blocks."""
    count = integer(index, 4, order='big')
    check(count == integer(index,84,order='big'), key)
    table = list(struct.iter_unpack('>4I', index[88:88+count*16]))
    out = []
    pos = 88+count*16
    for i, (ident, size, offset, start) in enumerate(table):
        end = table[i+1][3] if i+1<count else len(bank)
        check(offset == pos and size>=8 and start<end<=len(bank),i)
        check(bank[end-8:end-4]==b'HrSz' and integer(bank,end-4,order='big')==size,i)
        check(index[offset+8:offset+size]==bank[end-size:end-8],(key,i,'index copy'))
        pos += size
        p = start
        while p<end-size:
            first = p
            blocks = 0
            while True:
                tag = bank[p:p+4]
                length = integer(bank,p+4)
                check(length>=8 and p+length<=end-size,(key,p))
                expected = (b'SCHl',) if not blocks else (b'SCCl',) if blocks==1 else (b'SCDl',b'SCEl')
                check(tag in expected,(key,p,tag))
                p += length
                blocks += 1
                if tag==b'SCEl':
                    break
            out.append(dict(zdir_offset=key, group=f'{ident:08x}', offset=first,
                            bytes=p-first, blocks=blocks))
            while p<end-size and bank[p]==0:
                p+=1
            if bank[p:p+4]!=b'SCHl':
                break
    check(pos==len(index) and len(out)==bank.count(b'SCHl')==bank.count(b'SCEl'),key)
    return out


def audit(archives, uploads, root):
    def rows(name):
        with (root/name).open(encoding='utf-8-sig') as f:
            return list(csv.DictReader(f))
    entries = {int(r['zdir_offset']):r for r in rows('archive.csv')}
    def read(key):
        r = entries[key]
        with (archives/r['archive']).open('rb') as f:
            f.seek(int(r['offset']))
            data = f.read(int(r['bytes']))
        check(hashlib.sha256(data).hexdigest()==r['sha256'],key)
        return data
    dol, = uploads.glob('*/Speed.dol')
    names = names_from_dol(dol.read_bytes(),{e['name_hash'] for e in entries.values()})
    english = language_entries(read(4392))
    report, audio, subtitles, memory, revs, interfaces = [], [], [], [], [], []
    for row in rows('coverage.csv'):
        if 'opaque' not in row['status']:
            continue
        key = int(row['zdir_offset'])
        name = names.get(entries[key]['name_hash'], row['container'])
        b = read(key)
        size = len(b)
        count = 1
        tail = 0
        level = 'structure'
        if name.startswith('SUBTITLES'):
            family = 'subtitle timeline'
            cues = list(struct.iter_unpack('<H2xI', b))
            check(cues[-1][0]==65535 and all(a[0]<=z[0] for a,z in zip(cues,cues[1:])),key)
            count = len(cues)-1
            for tick,h in cues[:-1]:
                mode = 'clear' if h==0x1a20ba else 'text' if h in english else 'tutorial'
                if mode=='tutorial':
                    check(((h*33+95)*33+65)&0xffffffff in english,key)
                subtitles.append(dict(zdir_offset=key,time_tenths=tick,action=mode,string_key=f'{h:08x}'))
        elif name.startswith('SOUND\\NISREVDATA'):
            family = 'cinematic engine RPM'
            p = count = 0
            for car in range(16):
                n = integer(b,p)
                p += 4
                check(n<=4096 and p+12*n<=size,key)
                if n:
                    points = list(struct.iter_unpack('<fii', b[p:p+12*n]))
                    check(all(math.isfinite(t) for t,_,_ in points),key)
                    revs.append(dict(zdir_offset=key,car_slot=car,offset=p,points=n,
                                     max_time=max(t for t,_,_ in points),max_rpm=max(r for _,r,_ in points)))
                count += n
                p += n*12
            tail = size-p
        elif b.startswith(b'LOCH'):
            family = 'memory card locale'
            check(b[20:24]==b'LOCI' and b[196:200]==b'LOCL' and integer(b,200)==size-196,key)
            count = integer(b,208)
            check(count==integer(b,28)==40,key)
            for i in range(count):
                idx = integer(b,38+4*i,2)
                check(idx<count,key)
                offset = 196+integer(b,212+4*idx)
                check(372<=offset<size and offset%2==0,key)
                check('\0' in b[offset:].decode('utf-16le'),key)
        elif b.startswith(b'\xff\xfe'):
            family = 'credits'
            text = b.decode('utf-16')
            check(text.startswith('Need for Speed'),key)
            count = len(text.splitlines())
        elif b.startswith(b'MOIR'):
            family = 'sound interface'
            count = (integer(b,44,order='big')-40)//12
            for i in range(count):
                off = integer(b,44+12*i,order='big')
                check(40+12*count<=off<size,key)
                interfaces.append(dict(zdir_offset=key,slot=i,offset=off,
                                       label=b[off:b.index(0,off)].decode('ascii')))
        elif b.startswith(b'FX'):
            family = 'sound effects preset'
            check(integer(b,4,order='big')==size,key)
        elif b[8:12]==bytes.fromhex('99992153'):
            family = 'memory file'
            count = integer(b,12)
            for h,o,total,stored,_ in struct.iter_unpack('<5I',b[16:16+20*count]):
                check(o+stored<=size and stored<=total,key)
                matches = [k for k,r in entries.items() if r['name_hash']==f'{h:08x}'
                           and int(r['bytes'])==total and read(k)[:stored]==b[o:o+stored]]
                memory.append(dict(zdir_offset=key,offset=o,stored=stored,total=total,
                                   content_matches=' '.join(map(str,matches)),name_hash=f'{h:08x}'))
        elif name.endswith('.BIG'):
            family = 'audio stream bank'
            streams = audio_groups(b,read(key+72),key)
            audio.extend(streams)
            count = len(streams)
        elif name.endswith('.IDX'):
            family = 'audio group index'
            count = integer(b,4,order='big')
        elif name.endswith('.EVT'):
            family = 'audio event table'
            count = integer(b,16,2,'big')
            check(count==integer(read(key-24),10,2,'big'),key)
            level = 'header'
        elif key==10512:
            family = 'compressed Gameplay VPAK'
            check(decompress(b)==read(10464)==read(10488),key)
        elif b.startswith(b'BNR1'):
            family = 'GameCube banner'
            check(size==6496,key)
        elif key==10536:
            family = 'preculler script'
            count = len(b.splitlines())
        elif key==18144:
            family = 'frontend code overlay'
            level = 'path and header'
        elif b[16:36]==b'------MapTitle------' or name.endswith('.MXB'):
            family = 'mix map'
            count = 13
            at,order = (16,'>') if name.endswith('.MXB') else (48,'<')
            offsets = struct.unpack_from(order+'13I',b,at)
            check(list(offsets)==sorted(offsets) and offsets[-1]<size,key)
        elif key in (504,12360,1344,1368):
            family = 'memory card artwork' if name.endswith('.RAW') else 'possible icon'
            level = 'path and size' if name.endswith('.RAW') else 'tentative'
        elif key==9168:
            family = 'unknown ASCII record'
            level = 'unknown'
            check(b.isascii(),key)
        else:
            raise ValueError((key,name))
        report.append(dict(zdir_offset=key,path_or_hash=name,family=family,
                           evidence=level,records=count,rev_tail_bytes=tail))
    for label,table in [('review',report),('streams',audio),('subtitles',subtitles),
                        ('memory',memory),('revs',revs),('interfaces',interfaces)]:
        write(root/('deep-'+label+'.csv'),table)
        print(label,len(table))
    print(Counter(r['family'] for r in report))


if __name__=='__main__':
    audit(*map(Path,sys.argv[1:]))
