"""Read-only follow-up to catalog_disc. Export metadata, never game payloads."""
import csv
import hashlib
import json
from pathlib import Path
import struct
import sys
import zipfile
from collections import Counter
from catalog_disc import digest, write, check, name_hash
from extract_music_streams import inspect_segments
from frontend_flow_inventory import frontend_jdlz, package_info
from nfs_rockport import chunks, decode
from nfs_huff_reference import decode as huff


def sha(data):
    return hashlib.sha256(data).hexdigest()


def unpack(data):
    size, length = struct.unpack_from('<II', data, 8)
    if not 0 < size <= 32*1024*1024:
        raise ValueError('size')
    if data[:4] == b'JDLZ':
        if length > len(data):
            raise ValueError('length')
        raw, _ = frontend_jdlz(data[:length])
    elif data[:4] == b'HUFF':
        raw = huff(data[:length+16], size, instruction_limit=20000000, timeout_us=10000000)
    else:
        raise ValueError('format')
    check(len(raw) == size, 'compressed length')
    return raw


def scan(uploads, research, out):
    with (out/'archive.csv').open(encoding='utf-8-sig') as f:
        entries = list(csv.DictReader(f))
    sources = {}
    files = []
    for path in sorted(uploads.rglob('*')):
        if not path.is_file():
            continue
        key = digest(path)
        sources[key] = path.name
        files.append(dict(path=str(path.relative_to(uploads)), bytes=path.stat().st_size, sha256=key))
        if zipfile.is_zipfile(path):
            with zipfile.ZipFile(path) as archive:
                for item in archive.infolist():
                    if item.is_dir():
                        continue
                    data = archive.read(item)
                    files.append(dict(path=path.name+'/'+item.filename, bytes=len(data), sha256=sha(data)))
                    sources[sha(data)] = item.filename
    write(out/'uploads.csv',files)
    cache = research/'v018-decoded'
    decoded = {r['source_sha256']:r for r in json.loads((cache/'decoded-inputs.json').read_text())}
    def read(entry):
        with (research/'original-archives'/entry['archive']).open('rb') as f:
            f.seek(int(entry['offset']))
            data = f.read(int(entry['bytes']))
        check(sha(data) == entry['sha256'],entry['zdir_offset'])
        return data

    track, = [e for e in entries if e['candidate_paths']==r'TRACKS\L2RA.BUN']
    sections = decode(read(track))['sections']
    packages, coverage, blocks, regions = [], [], [], []
    def walk(data, parent, depth=0):
        if depth > 12 or len(data)<8 or not any(data[:128]):
            return 'opaque'
        if data[:4] in (b'JDLZ',b'HUFF'):
            try:
                raw = unpack(data)
            except ValueError:
                return 'compression unresolved'
            return 'decoded / '+walk(raw,parent+'/decoded',depth+1)
        if data[:4] == b'FEn\xe7':
            try:
                info = package_info(data)
            except ValueError:
                return 'unparsed FEng'
            packages.append(dict(zdir_offset=key, container=label, location=parent,
                                 name=info['name'], bytes=len(data), sha256=sha(data),
                                 references=' | '.join(info['resource_names'])))
            return 'FEng'
        try:
            records = []
            for record in chunks(data):
                if len(records)>=50000:
                    return 'record limit'
                records.append(record)
        except ValueError:
            return 'opaque'
        if not any(k for k,_,_ in records):
            return 'opaque'
        for kind, a, b in records:
            if not kind:
                continue
            path = f'{parent}/{kind:08x}@{a-8}'
            state = 'leaf'
            if kind==0x30210:
                state = walk(data[a+4:b],path+'/key+4',depth+1)
            elif kind & 0x80000000 or data[a:a+4] in (b'JDLZ',b'HUFF'):
                state = walk(data[a:b],path,depth+1)
            blocks.append(dict(zdir_offset=key, location=path, payload_bytes=b-a, status=state))
        return 'chunks'

    audio = research/'game-audio'
    banks = json.loads((audio/'decoded-manifest.json').read_text())['banks']
    indexed = {int(e['zdir_offset']):e for e in entries}
    clips = []
    for bank in banks:
        src = bank['source']
        off = src['directory_record_offset']
        check(indexed[off]['sha256']==src['sha256'],off)
        for sound in bank['streams']:
            check(digest(audio/sound['file'])==sound['sha256'],sound['file'])
            clips.append(dict(zdir_offset=off, **{k:sound[k] for k in
                ('index','rate','channels','frames','file','sha256')}))
    write(out/'bank-streams.csv',clips)
    music = research/'full-music'
    segments = []
    for path in sorted(music.glob('*.MUS')):
        mpf = path.with_suffix('.MPF')
        for part in (mpf,path):
            item, = [e for e in entries if e['candidate_paths']=='SOUND\\PFDATA\\'+part.name]
            check(digest(part)==item['sha256'],part)
        for seg in inspect_segments(path,mpf.read_bytes())[1]:
            segments.append(dict(zdir_offset=item['zdir_offset'],bank=path.name,
                                 archive_offset=int(item['offset'])+seg['offset'],**seg))
    write(out/'music-segments.csv',segments)
    for entry in entries:
        data = read(entry)
        key = entry['zdir_offset']
        for base in (r'FRONTEND\FRONTB_VM_NGC',r'GLOBAL\GLOBALB_VM_NGC',r'GLOBAL\INGAMEB_VM_NGC'):
            for ext in ('.LZC','.BUN'):
                if f'{name_hash(base+ext):08x}' == entry['name_hash']:
                    entry['candidate_paths']=base+ext
        label = entry['candidate_paths'] or '#'+entry['name_hash']
        start = len(blocks)
        if entry['sha256'] in decoded:
            row = decoded[entry['sha256']]
            raw = (cache/Path(row['decoded']).name).read_bytes()
            check(sha(raw)==row['sha256'],label)
            state = 'verified cache / '+walk(raw,'decoded')
        elif label == r'TRACKS\STREAML2RA.BUN':
            for sec in sections:
                a = sec['offset']
                part = data[a:a+sec['bytes']]
                check(len(part)==sec['bytes'],sec['id'])
                sub = walk(part,f"section-{sec['id']}")
                regions.append(dict(**sec, archive_offset=int(entry['offset'])+a, status=sub, sha256=sha(part)))
            state = 'stream sections'
        elif data[:4]==b'VPAK':
            state='VPAK streams'
            sizes=struct.unpack_from('<4I',data,20)
            for tag,size,at in zip(('BIN','VLT'),sizes[:2],sizes[2:]):
                check(at>=128 and at+size<=len(data),tag)
                blocks.append(dict(zdir_offset=key,location=f'{tag}@{at}',payload_bytes=size,status='vault stream'))
        elif not data:
            state = 'empty'
        elif data[:4] in (b'MVhd',b'ABKC',b'Gnsu',b'PFDx',b'\x7fELF') or label.endswith('.MUS'):
            state = 'specialized format'
        else:
            state = walk(data,'root')
        coverage.append(dict(zdir_offset=key, container=label, status=state,
                             chunks=len(blocks)-start, exact_upload=sources.get(entry['sha256'],'') if data else ''))
    for name,rows in [('coverage',coverage),('ui-packages',packages),('chunks',blocks),('sections',regions)]:
        write(out/(name+'.csv'),rows)
        print(name,len(rows),Counter(r.get('status') for r in rows).most_common(10),flush=True)


if __name__ == '__main__':
    scan(*map(Path,sys.argv[1:]))
