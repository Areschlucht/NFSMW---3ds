#!/usr/bin/env python3
"""Package the current executable and exactly the validated runtime asset list.

No directory walk: emulator controls, aliases, saves and unlisted research files
cannot enter the archive. Original assets remain private, outside source Git.
"""
import argparse
import hashlib
import json
from pathlib import Path, PurePosixPath
import subprocess
import zipfile

ROOT=Path(__file__).resolve().parents[1]

def sha(path):
    with path.open('rb') as f:
        return hashlib.file_digest(f,'sha256').hexdigest()

def package(args):
    staged=json.loads((args.assets/'integration-assets.json').read_text())
    rows=[];files=[];names=set()
    for row in staged['files']:
        name=row['path'];parts=PurePosixPath(name).parts
        if not parts or PurePosixPath(name).is_absolute() or '..' in parts or '\\' in name or name in names:
            raise ValueError('Unsafe or duplicate runtime path: '+name)
        if 'aliases' in parts or any(part.startswith('qa-') for part in parts):
            raise ValueError('Private QA/save path in runtime manifest: '+name)
        source=args.assets/name
        if source.stat().st_size!=row['bytes'] or sha(source)!=row['sha256']:
            raise ValueError('Runtime file differs from staged manifest: '+name)
        names.add(name);files.append((source,name))
        rows.append({k:row[k] for k in ('path','bytes','sha256')})
    base=args.binary.with_suffix('') if args.binary.suffix=='.3dsx' else args.binary
    for extension,signature in (('.3dsx',b'3DSX'),('.smdh',b'SMDH')):
        source=Path(str(base)+extension)
        with source.open('rb') as f:
            if f.read(4)!=signature:
                raise ValueError('Invalid application header: '+str(source))
        name='nfsmw-rockport'+extension
        if name in names:
            raise ValueError('Executable also present in asset list')
        names.add(name);files.append((source,name))
        rows.append(dict(path=name,bytes=source.stat().st_size,sha256=sha(source)))
    commit=subprocess.check_output(['git','rev-parse','HEAD'],cwd=ROOT,text=True).strip()
    dirty=bool(subprocess.check_output(['git','diff','--name-only','HEAD'],cwd=ROOT,text=True).strip())
    info=dict(version=args.version,type='private development snapshot',source_commit=commit,
        source_tree_dirty=dirty,completed_game=False,day_night_cycle=False,files=rows)
    required_base=getattr(args,'requires_base',None)
    if required_base:info['requires_base']=required_base
    notes=('NFS MW 3DS '+args.version+'\n\n'
        'Extract the 3ds folder onto the SD card root. Merge the existing folder\n'
        'and replace runtime files when asked. Keep your existing aliases/saves.\n'
        'Launch /3ds/nfsmw-rockport/nfsmw-rockport.3dsx through Homebrew Launcher.\n\n'
        'Development snapshot: the original game baseline is unfinished.\n'
        'Emulator checks passed; stability on your 3DS is not yet confirmed.\n'
        'This build requests New 3DS high clock and L2 cache.\n'
        'No player saves or QA controls are\n'
        'included in this archive. This is not a completed public release.\n')
    if required_base:
        notes+='\nUPDATE ONLY: requires the full '+required_base+' installation.\n'
    args.output.parent.mkdir(parents=True,exist_ok=True)
    prefix='3ds/nfsmw-rockport/'
    with zipfile.ZipFile(args.output,'x',compression=zipfile.ZIP_DEFLATED,compresslevel=1) as archive:
        for source,name in files:
            archive.write(source,prefix+name)
        archive.writestr(prefix+'build-info.json',json.dumps(info,indent=2)+'\n')
        archive.writestr('INSTALL.txt',notes)
    with zipfile.ZipFile(args.output) as archive:
        if len(archive.namelist())!=len(rows)+2 or len(set(archive.namelist()))!=len(rows)+2:
            raise ValueError('Unexpected archive member list')
        for row in rows:
            with archive.open(prefix+row['path']) as f:
                if hashlib.file_digest(f,'sha256').hexdigest()!=row['sha256']:
                    raise ValueError('Archive verification failed: '+row['path'])
    digest=sha(args.output)
    args.output.with_suffix('.zip.sha256').write_text(digest+'  '+args.output.name+'\n')
    result=dict(zip=str(args.output),bytes=args.output.stat().st_size,sha256=digest,files=len(rows)+2,
        source_commit=commit,source_tree_dirty=dirty)
    print(json.dumps(result,indent=2))

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--assets',type=Path,required=True)
    parser.add_argument('--binary',type=Path,required=True,help='Executable base name, with or without .3dsx')
    parser.add_argument('--output',type=Path,required=True)
    parser.add_argument('--version',required=True)
    parser.add_argument('--requires-base',help='Identify required full installation for an update ZIP')
    package(parser.parse_args())
