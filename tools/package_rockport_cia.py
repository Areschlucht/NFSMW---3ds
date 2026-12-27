"""Build a private CIA from a dedicated NFS_ROMFS ELF and staged game data."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import tempfile
from PIL import Image, ImageOps

def run(*args):
    subprocess.run(args, check=True)

def digest(path):
    with path.open('rb') as f:
        return hashlib.file_digest(f,'sha256').hexdigest()

def stage_ambience(archive, root):
    # USA ParameterMapLayerHeader NameHash = bStringHash("Ambience").
    with archive.open('rb') as stream:
        stream.seek(299040608)
        layer = stream.read(8296)
    if hashlib.sha256(layer).hexdigest() != 'b9819402ef5deae487e914e18f1fcaf188195857e4dbf57fd3afde71ce70ddcb':
        raise ValueError('Unexpected USA Ambience layer')
    for index in range(31, 40):
        if not (root / f'music/mw_music_{index:03d}.nag').is_file():
            raise ValueError(f'Missing ambient segment {index}')
    target = root / 'audio/ambience.map'
    target.parent.mkdir(exist_ok=True)
    target.write_bytes(layer)


def stage_score(source, manifest, root):
    banks = json.loads(manifest.read_text())
    if banks.get('schema') != 1:
        raise ValueError('Unknown score manifest')
    music = root/'music'
    music.mkdir(exist_ok=True)
    total = 0
    for bank, count in enumerate((383, 283, 327, 317), 1):
        clips = banks['banks'][f'MW_MUS_{bank}']['clips']
        if len(clips) != count:
            raise ValueError(f'Incomplete score bank {bank}')
        for index, row in enumerate(clips):
            name = f'mw_mus_{bank}_{index:03d}.nag'
            target = music/name
            if (row['file'] != name or row['source_index'] != index or
                    row['sample_rate'] != 24000 or row['channels'] != 2 or target.exists()):
                raise ValueError(f'Invalid score clip {name}')
            shutil.copyfile(source/name, target)
            if target.stat().st_size != row['bytes'] or digest(target) != row['sha256']:
                raise ValueError(f'Corrupt score clip {name}')
            total += row['bytes']
    return total


def package(a):
    if b'romfs:/world.mwp' not in a.elf.read_bytes():
        raise ValueError('Rebuild with NFS_ROMFS in a separate build directory')
    rows=json.loads((a.assets/'integration-assets.json').read_text())['files']
    a.output.parent.mkdir(exist_ok=True,parents=True)
    with tempfile.TemporaryDirectory(dir=a.output.parent.resolve()) as tmp:
        base=Path(tmp)
        root=base/'romfs'
        for row in rows:
            name=row['path']
            if any(p in ('','.','..') or p.startswith(('qa-','aliases','career-0')) for p in name.split('/')) or '\\' in name or ':' in name or name.endswith(('.sav','.bak','.nps','.ncs','.pending','.log')):
                raise ValueError(name)
            target=root/name
            target.parent.mkdir(parents=True,exist_ok=True)
            if target.exists():
                raise ValueError(name)
            shutil.copyfile(a.assets/name,target)
            if target.stat().st_size!=row['bytes'] or digest(target)!=row['sha256']:
                raise ValueError(name)
        for name in ('world.mwp','world.nwc','world-streaming.bin','frontend-original/card-english.loc','cars/catalog.nvc'):
            if not (root/name).is_file():
                raise ValueError(name)
        if getattr(a, 'shifts', None):
            from build_shift_audio import build as build_shifts
            build_shifts(*a.shifts, root/'audio/shifts')
        if getattr(a, 'lamp_sources', None):
            from build_vehicle_lamps import build as build_lamps
            build_lamps(a.lamp_sources, root, root/'lights')
        if getattr(a, 'radio', None):
            from build_police_radio import build as build_radio
            build_radio(*a.radio, root/'speech/radio')
        if getattr(a,'driving_audio',None):
            from build_driving_loops import build
            build(a.driving_audio,root/'audio')
            if getattr(a,'collision_bundle',None):
                from build_impact_audio import build as build_impacts
                build_impacts(a.collision_bundle,a.driving_audio,root/'audio/impacts.nip')
        score_size = 0
        if getattr(a, 'score', None) or getattr(a, 'score_manifest', None):
            if not (a.score and a.score_manifest):
                raise ValueError('Supply both --score and --score-manifest')
            score_size = stage_score(a.score, a.score_manifest, root)
        if getattr(a,'rev_archive',None):
            stage_ambience(a.rev_archive, root)
            from build_rockport_gauge import build as build_gauge
            build_gauge(a.rev_archive,root/'gauge.ngd')
            if getattr(a,'pursuit_hud',None):
                from build_pursuit_hud import build as build_pursuit
                build_pursuit(a.rev_archive,a.collision_bundle,*a.pursuit_hud,root/'ui.nui',root/'police.nph')
            from nis_revs import stage
            stage(a.rev_archive,root/'audio/revs')
        if getattr(a,'minimap',None):
            shutil.copyfile(a.minimap,root/'minimap.nmm')
        component=a.opendsp/'opendsp.cdc'
        if digest(component)!='0039935e1f4dc4962d7331f557a88c110beea3144276de1a477d4dec71c7e500':
            raise ValueError('Expected OpenDSP 1.3.1')
        shutil.copyfile(component,root/'opendsp.cdc')
        shutil.copyfile(a.opendsp/'LICENSE',root/'OpenDSP-LICENSE.txt')
        if getattr(a,'home_icon',None):
            from rockport_home import build as build_home
            build_home(a.lamp_sources,a.home_icon,a.audio,base)
        else:
            logo=Image.open(a.logo).convert('RGBA')
            for name,size in [('icon',(48,48)),('banner',(256,128))]:
                ImageOps.pad(logo,size,color='black').save(base/(name+'.png'))
            run('bannertool','makesmdh','-s','NFS Most Wanted','-l','Need for Speed Most Wanted (3DS dev)','-p','NFSMW 3DS','-i',base/'icon.png','-o',base/'icon.icn')
            run('bannertool','makebanner','-i',base/'banner.png','-a',a.audio,'-o',base/'banner.bnr')
        # The default application memory mode leaves too little normal heap
        # for the physics collision caches once the race grid is resident.
        # Apply the New 3DS setting only to the temporary packaging template.
        rsf=base/'rockport.rsf'
        template=a.rsf.read_text()
        if 'AccessControlInfo:' not in template or 'SystemModeExt:' in template:
            raise ValueError('Expected the stock Anemone3DS AccessControlInfo template')
        rsf.write_text(template.replace('AccessControlInfo:', 'AccessControlInfo:\n  SystemModeExt: 124MB',1))
        out=base/'app.cia'
        run('makerom','-f','cia','-o',out,'-rsf',rsf,'-elf',a.elf,'-icon',base/'icon.icn','-banner',base/'banner.bnr','-DAPP_TITLE=NFSMW','-DAPP_PRODUCT_CODE=CTR-P-MW3D','-DAPP_UNIQUE_ID=0xE7A39','-DAPP_ROMFS='+str(root))
        with out.open('rb') as f:
            if f.read(4)!=b'\x20\x20\0\0' or out.stat().st_size<score_size+sum(r['bytes'] for r in rows):
                raise ValueError('Invalid CIA size or header')
        print(len(rows),digest(out))
        out.replace(a.output)

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    for name in ('assets','opendsp','logo','audio','rsf','elf','output'):
        parser.add_argument('--'+name,required=True,type=Path)
    parser.add_argument('--pursuit-hud',nargs=2,type=Path)
    parser.add_argument('--collision-bundle',type=Path)
    parser.add_argument('--shifts', nargs=3, type=Path, metavar=('ATTRIBUTES','DOL','AUDIO'))
    parser.add_argument('--home-icon', type=Path, help='Animated BMW banner (requires --lamp-sources)')
    parser.add_argument('--lamp-sources', type=Path)
    parser.add_argument('--radio', nargs=3, type=Path, metavar=('DOL','SPEECH','DECODER'))
    parser.add_argument('--driving-audio',type=Path)
    parser.add_argument('--score',type=Path)
    parser.add_argument('--score-manifest',type=Path)
    parser.add_argument('--rev-archive',type=Path)
    parser.add_argument('--minimap',type=Path)
    package(parser.parse_args())
