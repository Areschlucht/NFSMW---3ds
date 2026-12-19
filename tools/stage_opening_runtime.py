#!/usr/bin/env python3
"""Stage privately converted opening-career inputs; never make a release ZIP.

Only known native formats are copied. Existing player save files and executables
are left untouched and excluded from the manifest. A stale executable from the
base preview is deliberately not copied. Run again after profile regeneration.
"""
import argparse
import hashlib
import json
import math
from pathlib import Path
import re
import shutil
import struct
import zlib
from build_frontend_scene import build_frontend_scene, build_frontend_stances
from build_frontend_camera import build_frontend_camera

MODELS = ('COBALTSS', 'GTI', 'IS300', 'PUNTO', 'TRAFHA', 'COPMIDSIZE',
          'MUSTANGGT', 'SUPRA', 'SLR', 'GTO', 'IMPREZAWRX', 'RX8')


def digest(path):
    h = hashlib.sha256()
    with path.open('rb') as f:
        for block in iter(lambda: f.read(1024 * 1024), b''):
            h.update(block)
    return h.hexdigest()


def catalog_rows(data):
    if len(data) < 256:
        raise ValueError('Truncated native vehicle catalog')
    magic, version, size, crc, count, at, stride, reserved = struct.unpack_from('<4s7I', data)
    if version not in (1, 2) or (magic, size, at, stride, reserved) != (b'NVC1', len(data), 96, 160, 0):
        raise ValueError('Unsupported native vehicle catalog')
    if not 0 < count <= 128 or size != 96 + count * 160 or zlib.crc32(data[16:]) != crc:
        raise ValueError('Invalid native vehicle catalog extent/CRC')
    rows = {}
    for n in range(count):
        row = data[96+n*160:96+(n+1)*160]
        name = row[24:56].split(b'\0', 1)[0].decode('ascii')
        if not re.fullmatch(r'[A-Z0-9_]+', name) or name in rows:
            raise ValueError('Invalid/duplicate native vehicle ID')
        rows[name] = row
    return rows


def merge_catalogs(paths, extra_path=None):
    rows = {}
    provenance = None
    for path in [*paths, *([extra_path] if extra_path else [])]:
        data = path.read_bytes()
        current = catalog_rows(data)
        if provenance is not None and data[32:96] != provenance:
            raise ValueError('Vehicle attribute/part sources differ')
        provenance = data[32:96]
        for name, row in current.items():
            flags = struct.unpack_from('<I', row, 20)[0]
            if flags & ~1 or (struct.unpack_from('<I', data, 4)[0] == 1 and flags):
                raise ValueError('Unknown source vehicle flags')
            if name in rows and rows[name] != row:
                if extra_path and path == extra_path:
                    # Preserve already integrated opening models/materials;
                    # only augment actual source PlayerUsable metadata.
                    prior = bytearray(rows[name])
                    if prior[4:8] != row[4:8]:
                        raise ValueError('Expanded ecar identity differs ' + name)
                    struct.pack_into('<I', prior, 20, struct.unpack_from('<I', prior, 20)[0] | flags)
                    rows[name] = bytes(prior)
                    continue
                raise ValueError('Different catalog records for ' + name)
            rows[name] = row
    if not extra_path and set(rows) != set(MODELS):
        raise ValueError('Unexpected merged vehicle coverage: ' + repr(sorted(rows)))
    ecar = set()
    frontend = set()
    for row in rows.values():
        fe, ec = struct.unpack_from('<II', row)
        if not ec or ec in ecar or (fe and fe in frontend):
            raise ValueError('Ambiguous merged source collection key')
        ecar.add(ec)
        if fe:
            frontend.add(fe)
    output = bytearray(96) + b''.join(rows[n] for n in sorted(rows))
    struct.pack_into('<4s7I', output, 0, b'NVC1', 2 if extra_path else 1, len(output), 0, len(rows), 96, 160, 0)
    output[32:96] = provenance
    struct.pack_into('<I', output, 12, zlib.crc32(output[16:]))
    return bytes(output), rows


def body_origin(body, scene, half):
    bounds = scene.get('source_bounds_viewer', scene.get('source_bounds'))
    if not bounds or len(bounds) != 2 or any(len(v) != 3 for v in bounds):
        raise ValueError('Missing source normalization bounds')
    center = [(bounds[0][a]+bounds[1][a])/2 for a in range(3)]
    actual_half = max(bounds[1][a]-bounds[0][a] for a in range(3))/2
    if not math.isclose(actual_half, half, rel_tol=1e-7, abs_tol=1e-7):
        raise ValueError('NFM normalization/profile extent differs')
    if 'center_viewer' in scene and any(abs(x-y)>1e-7 for x,y in zip(center,scene['center_viewer'])):
        raise ValueError('Source normalization center differs')
    magic,version,count,batches,textures,size,crc,reserved=struct.unpack_from('<4s7I',body)
    if magic!=b'NFM1' or version not in (1,2) or reserved or len(body)!=32+size or zlib.crc32(body[32:])!=crc:
        raise ValueError('Invalid normalized NFM source')
    stride=32 if version==1 else 48
    at=32+16*(batches+textures)
    if at+count*stride!=len(body):
        raise ValueError('Invalid normalized NFM extent')
    low=[float('inf')]*3;high=[-float('inf')]*3
    for n in range(count):
        xyz=struct.unpack_from('<3f',body,at+n*stride)
        for a in range(3):
            value=xyz[a]*half+center[a]
            low[a]=min(low[a],value);high[a]=max(high[a],value)
    if any(abs(low[a]-bounds[0][a])>1e-5 or abs(high[a]-bounds[1][a])>1e-5 for a in range(3)):
        raise ValueError('NFM source-bounds reconstruction differs')
    packet=struct.pack('<4sIIf3f',b'NVO1',1,crc,half,*center)
    return packet+struct.pack('<I',zlib.crc32(packet))


def stage(base, research, destination, attributes=None):
    planned = {}
    generated = {}
    generated['frontend-scene.nfp'] = build_frontend_scene(json.loads(
        (research/'menu-reference/frontend-source-placement.json').read_text()))
    generated['frontend-camera.nfa'] = build_frontend_camera(json.loads(
        (research/'menu-reference/frontend-source-placement.json').read_text()))

    def add(source, name):
        source = Path(source)
        if not source.is_file() or source.is_symlink():
            raise ValueError('Missing/nonregular native asset: ' + str(source))
        if name in planned or name in generated:
            raise ValueError('Duplicate staging destination: ' + name)
        planned[name] = source

    def tree(source, target, pattern):
        files = sorted(source.glob(pattern))
        if not files:
            raise ValueError('No native assets matching ' + str(source / pattern))
        for p in files:
            add(p, target + '/' + p.name)

    # Original FEng packages and converted original art/metrics. These are
    # private game assets, never part of a source-only Git checkpoint.
    frontend_inventory = json.loads((research/'frontend-flow/inventory.json').read_text())
    for package in frontend_inventory['packages']:
        source = research/'frontend-flow'/package['name']
        if source.name != package['name'] or digest(source) != package['decoded_sha256']:
            raise ValueError('Original frontend package differs: ' + package['name'])
        add(source, 'frontend-original/packages/' + package['name'])
    tree(research/'feng-resources-20261212/all-original/resources',
         'frontend-original/resources', '*.nfr')
    # Original default-alpha, scroller bookends and Alias Manager icons.
    # The supplemental conversion also shares several existing resources;
    # accept duplicates only when their complete native files agree.
    for bank in ('default-original', 'menu-original'):
        for source in sorted((research/'feng-resources-20261212'/bank/'resources').glob('*.nfr')):
            name = 'frontend-original/resources/' + source.name
            if name in planned:
                if digest(source) != digest(planned[name]):
                    raise ValueError('Different supplemental frontend resource: ' + name)
            else:
                add(source, name)
    tree(research/'feng-fonts-20261212/fonts', 'frontend-original/fonts', '*.nff')
    add(research/'menu-reference/native-feng-math.nmt', 'frontend-original/math.nmt')
    add(research/'feng-resources-20261212/english.nll', 'frontend-original/english.nll')
    add(research/'frontend-fng-layout-20261212/LOCALE_ENGLISH.loc', 'frontend-original/card-english.loc')

    for name in ('body.nfm', 'wheels.nwa', 'road.nrd', 'ui.nui',
                 'world-streaming.bin', 'world.mwp', 'world.nwc'):
        add(base/name, name)
    tree(base/'car-textures', 'car-textures', '*.t3x')
    origin_sources = {}
    bmw = research/'bmw/scene-v0.18-source-normals'
    if digest(base/'body.nfm') != digest(bmw/'body.nfm'):
        raise ValueError('BMW normalization metadata does not bind staged body')
    bmw_half = struct.unpack_from('<f', (base/'road.nrd').read_bytes(), 20)[0]
    generated['body.origin'] = body_origin((base/'body.nfm').read_bytes(),
        json.loads((bmw/'scene.json').read_text()), bmw_half)
    origin_sources['body.origin'] = {'source_scene_sha256': digest(bmw/'scene.json'),
                                   'source_body_sha256': digest(base/'body.nfm')}
    mapping = {
        'opening-career.nfc': 'opening-career/native-v3/opening-career.nfc',
        'career-progression.ncp': 'career-progression/native-v1/career-progression.ncp',
        'knockout.nkp': 'race-knockout/knockout.nkp',
        'opponent-performance.nrs': 'opponent-performance/native-v1/opponent-performance.nrs',
        'events.nre': 'race-story/events-v3.nre',
        'free-roam.nfd': 'free-roam-destinations/free-roam.nfd',
        'destination-icons.nfi': 'free-roam-destinations/icons-v1/destination-icons.nfi',
        'shop-prices.nsp': 'parts-shop/source-prices-v1/shop-prices.nsp',
        'shop-baseline.nsb': 'parts-shop/source-baseline-v1/shop-baseline.nsb',
        'shop-awards.nsa': 'parts-shop/source-awards-v1/shop-awards.nsa',
        'upgrade-parts.nup': 'parts-shop/source-components-v1/upgrade-parts.nup',
        'performance-bank.npb': 'parts-shop/installed-bank-v1/performance-bank.npb',
        'visual-looks.nvl': 'visual-treatment/native-v1/visual-looks.nvl',
        'sun.nsu': 'lighting-source/native-v1/sun.nsu',
        'menu-icons.nmi': 'menu-reference/icons-v1/menu-icons.nmi',
        'camera.ncp': 'menu-reference/source-camera-v3/camera.ncp',
        'frontend-top.nut': 'frontend-two-screen/native-v1/frontend-top.nut',
        'exploration.nws': 'free-roam-activation/exploration.nws',
        'career-bin15.nws': 'free-roam-activation/career-bin15.nws',
        'opening-nis.nni': 'opening-nis/native-camera-v2/opening-cameras.nis',
        'opening-nis-actors.nna': 'opening-nis/native-actors-v1/opening-nis-actors.nna',
        'opening-nis-actions.nac': 'opening-nis/native-actions-v1/opening-nis-actions.nac',
        'opening-nis-vehicles.nvb': 'opening-nis/native-vehicles-v1/opening-nis-vehicles.nvb',
        'road-network.mwt': 'street-systems/native-v1/road-network.mwt',
        'opponents.nro': 'opening-opponents/native-career-v3/opening-opponents.nro',
        'ai-race-potentials.nap': 'ai-source/potentials-native-v2/ai-race-potentials.nap',
        'career-rewards.nrp': 'career-rewards/native-v1/career-rewards.nrp',
        'career-rivals.ncb': 'career-rivals/native-v1/career-rivals.ncb',
        'career-series.nch': 'career-series/native-v1/career-series.nch',
        'pursuit-progress.npm': 'pursuit-progress/progress-v2.npm',
        'pursuit.npp': 'opening-pursuit/native-v1/opening-pursuit.npp',
        'breakables.nbp': 'breakable-instances/native-v1/breakables.nbp',
        'speech/cellcall10.nvs': 'opening-story-services/cellcall10-v1.nvs',
    }
    for target, source in mapping.items():
        add(research/source, target)
    tree(research/'career-movies/native-v1', 'movies', '*.nvm')
    tree(research/'career-worlds/native-v1', 'career-worlds', '*.nws')
    tree(research/'vehicle-world/reactions-native-v1', 'physics/reactions', '*.nrx')
    tree(research/'vehicle-world/reactions-native-v1', 'physics/reactions', '*.nrb')
    for tier in range(1, 17):
        tree(research/'race-activation/native-all-tiers'/('bin%d' % tier),
             'race-state/bin%d' % tier, '*.nws')
    for scene in ('PLATFORMCRIB', 'CAREER_SAFEHOUSE', 'CAR_LOT',
                  'CUSTOMIZATION_SHOP', 'CUSTOMIZATION_SHOP_BACKROOM'):
        source = research/'menu-reference/platform-native-v1'/scene
        for name in ('platform.nfm', 'placement.bin'):
            add(source/name, 'platforms/'+scene+'/'+name)
        tree(source/'textures', 'platforms/'+scene+'/textures', '*.t3x')
    marker_source = research/'free-roam-destinations/world-geometry-v2'
    marker_bindings = json.loads((marker_source/'bindings.json').read_text())
    for row in marker_bindings['bindings']:
        if 'directory' not in row:
            continue
        name = row['directory']
        if not re.fullmatch(r'ICON_[0-9]{2}', name):
            raise ValueError('Invalid original marker directory')
        folder = marker_source/name
        for asset in ('platform.nfm', 'marker.origin'):
            add(folder/asset, 'destination-markers/'+name+'/'+asset)
        tree(folder/'textures', 'destination-markers/'+name+'/textures', '*.t3x')
    sources = [research/'starter-cars/native-v2',
               research/'opening-police-car/v1',
               research/'opening-opponent-assets/v1']
    expanded = next((research/('all-native-cars/'+version) for version in ('v7', 'v6', 'v5', 'v4', 'v3') if (research/('all-native-cars/'+version)/'coverage.json').is_file()), research/'all-native-cars/v3')
    extra_path = expanded/'catalog.nvc' if (expanded/'coverage.json').is_file() else None
    catalog, rows = merge_catalogs([p/'catalog.nvc' for p in sources], extra_path)
    if extra_path:
        sources.append(expanded)
        add(expanded/'coverage.json', 'cars/coverage.json')
    generated['cars/catalog.nvc'] = catalog
    camera = planned['camera.ncp'].read_bytes()
    if (camera[:4] != b'NCP2' or struct.unpack_from('<I', camera, 8)[0] != len(camera)
            or struct.unpack_from('<I', camera, 12)[0] != zlib.crc32(camera[16:])):
        raise ValueError('Invalid source camera packet')
    camera_count, camera_at, camera_stride = struct.unpack_from('<3I', camera, 16)
    camera_keys = {struct.unpack_from('<I', camera, camera_at+i*camera_stride)[0]
                   for i in range(camera_count)}
    for name, row in rows.items():
        if struct.unpack_from('<I', row, 4)[0] not in camera_keys:
            raise ValueError('Missing source camera for native car ' + name)
    if attributes is None:
        attributes = Path('/workspace/attachments/857a1856-1b3b-4be1-8a91-42f437324e6f/ATTRIBUTES.BIN')
    stance_models = {name: struct.unpack_from('<I', row, 4)[0] for name, row in rows.items()}
    stance_models['BMWM3GTRE46'] = 0x4e085fb3
    stances, stance_provenance = build_frontend_stances(attributes.read_bytes(), stance_models)
    for name, data in stances.items():
        generated['body.stance' if name == 'BMWM3GTRE46' else 'cars/'+name+'/body.stance'] = data
        values = stance_provenance[name]['stock_fields']['FECompressions']['value']['values']
        tires = stance_provenance[name]['stock_fields']['TireOffsets']['value']['values']
        key = int(stance_provenance[name]['ecar_key'], 16)
        # Source LookupWheelPosition returns TireOffsetsXYZ with one fadds of
        # FECompressions[wheel>>1] to Z. Encode absolute desired stock mounts;
        # never add compression blindly to a legacy artwork-fitted NWA pivot.
        positions = []
        for i, tire in enumerate(tires):
            z = struct.unpack('<f', struct.pack('<f', tire[2]+values[i>>1]))[0]
            positions.extend((tire[0], tire[1], z))
        wheel_data = struct.pack('<4sI12fI', b'NFW2', key, *positions, 2)
        wheel_data += struct.pack('<I', zlib.crc32(wheel_data))
        generated['wheels.frontend' if name == 'BMWM3GTRE46' else 'cars/'+name+'/wheels.frontend'] = wheel_data
    for name in sorted(rows):
        parents = [p/name for p in sources if (p/name).is_dir()]
        if not parents:
            raise ValueError('Missing model source ' + name)
        source = parents[0]
        for asset in ('body.nfm', 'wheels.nwa'):
            add(source/asset, 'cars/'+name+'/'+asset)
        body_crc, wheel_crc = struct.unpack_from('<II', rows[name], 8)
        if struct.unpack_from('<I', (source/'body.nfm').read_bytes(), 24)[0] != body_crc:
            raise ValueError('Body CRC/catalog mismatch ' + name)
        if struct.unpack_from('<I', (source/'wheels.nwa').read_bytes(), 20)[0] != wheel_crc:
            raise ValueError('Wheel CRC/catalog mismatch ' + name)
        tree(source/'textures', 'cars/'+name+'/textures', '*.t3x')
        origin_name = 'cars/'+name+'/body.origin'
        generated[origin_name] = body_origin((source/'body.nfm').read_bytes(),
            json.loads((source/'scene.json').read_text()),struct.unpack_from('<f',rows[name],16)[0])
        origin_sources[origin_name] = {'source_scene_sha256': digest(source/'scene.json'),
                                     'source_body_sha256': digest(source/'body.nfm')}
    music = research/'game-audio/music/native-v1'
    if (music/'manifest.json').is_file():
        tree(music, 'music', '*.nag')
        add(music/'manifest.json', 'music/manifest.json')
    effects = research/'game-audio/native-v1'
    if (effects/'manifest.json').is_file():
        tree(effects, 'audio', '*.nag')
        add(effects/'manifest.json', 'audio/manifest.json')
    ginsu = research/'game-audio/ginsu-native-v1'
    if (ginsu/'bindings.ngb').is_file():
        add(ginsu/'bindings.ngb', 'audio/ginsu/bindings.ngb')
        tree(ginsu, 'audio/ginsu', '*.ngi')
        if (ginsu/'manifest.json').is_file():
            add(ginsu/'manifest.json', 'audio/ginsu/manifest.json')
    sky = research/'sky/native-v1'
    if (sky/'scene.json').is_file():
        tree(sky, 'sky', '*.nfm')
        tree(sky, 'sky', '*.origin')
        tree(sky/'textures', 'sky/textures', '*.t3x')
        add(sky/'scene.json', 'sky/scene.json')
    shadows = research/'shadow-bounds/native-v1'
    for model in ('BMWM3GTRE46', 'COBALTSS', 'GTI', 'IS300', 'PUNTO'):
        add(shadows/model/'body.nhb', 'shadow-bounds/'+model+'.nhb')
    if (shadows/'carshadow.t3x').is_file():
        add(shadows/'carshadow.t3x', 'shadow/carshadow.t3x')
        add(shadows/'texture-manifest.json', 'shadow/texture-manifest.json')
    projected = research/'projected-shadow/native-v1'
    if (projected/'shadowramp.t3x').is_file():
        add(projected/'shadowramp.t3x', 'shadow/shadowramp.t3x')
        add(projected/'texture-manifest.json', 'shadow/projected-texture-manifest.json')
    if (projected/'projected-shadow.nkp').is_file():
        add(projected/'projected-shadow.nkp', 'shadow/projected-shadow.nkp')
    # Bind every stock profile to its source body, owner and collision data.
    # Some physical profiles deliberately share the same source collision model.
    roster = research/'roster-physics/native-v1'
    bindings = json.loads((roster/'manifest.json').read_text())
    owners = json.loads((research/'vehicle-owner/native-v1/manifest.json').read_text())
    bodies = json.loads((research/'body-spec/native-v1/manifest.json').read_text())
    profile_names = set(bindings['profiles'])
    if profile_names != set(owners['profiles']) or profile_names != set(bodies['profiles']):
        raise ValueError('Source body/owner/physics profile coverage differs')
    profiles = {}
    for name, row in sorted(bindings['profiles'].items()):
        if not re.fullmatch(r'[a-z0-9_]+', name):
            raise ValueError('Invalid physical profile name ' + name)
        owner = owners['profiles'][name]
        if owner['physical_key'] != row['physical_key']:
            raise ValueError('Source owner/runtime physical identity differs ' + name)
        for suffix, parent in [('ndp', roster), ('mmp', roster), ('nvr', roster),
                               ('nbs', research/'body-spec/native-v1'),
                               ('nvp', research/'vehicle-owner/native-v1')]:
            add(parent/(name+'.'+suffix), 'physics/'+name+'.'+suffix)
        for source, expected in [(roster/row['runtime_file'], row['runtime_sha256']),
                                 (roster/row['collision_file'], row['collision_sha256']),
                                 (research/'vehicle-owner/native-v1'/owner['file'], owner['sha256'])]:
            if digest(source) != expected:
                raise ValueError('Source physical binding hash differs ' + str(source))
        collision = 'physics/'+row['collision_file']
        if collision not in planned:
            add(roster/row['collision_file'], collision)
        profiles[name] = {'collision_file': row['collision_file'],
                          'collision_model_key': row['model_key'],
                          'collision_sha256': row['collision_sha256'],
                          'physical_key': row['physical_key'],
                          'runtime_file': name+'.nvr',
                          'body_file': name+'.nbs', 'owner_file': name+'.nvp'}
    nis_bodies = research/'opening-nis/native-bodies-v1'
    nis_manifest = json.loads((nis_bodies/'manifest.json').read_text())
    for name, row in nis_manifest['profiles'].items():
        for filename, expected in row['files'].items():
            if Path(filename).name != filename:
                raise ValueError('Invalid NIS body filename')
            source = nis_bodies/filename
            if source.stat().st_size != expected['bytes'] or digest(source) != expected['sha256']:
                raise ValueError('NIS body source digest differs ' + filename)
            destination_name = 'physics/'+filename
            if destination_name in planned:
                if digest(planned[destination_name]) != expected['sha256']:
                    raise ValueError('Normal/NIS source component differs ' + filename)
            else:
                add(source, destination_name)
    add(nis_bodies/'body-bindings.ndb', 'physics/body-bindings.ndb')
    add(research/'driving-session/source-world-grid.carp', 'physics/world-grid.carp')
    add(research/'driving-session/driving-surfaces.nds', 'physics/surfaces.nds')
    generated['physics/vehicle-bindings.json'] = (json.dumps(
        {'schema': 2, 'profiles': profiles}, indent=2)+'\n').encode('ascii')
    binding_rows = []
    for name, row in profiles.items():
        bounds = Path(row['collision_file'])
        if bounds.name != row['collision_file'] or bounds.suffix != '.bnd':
            raise ValueError('Invalid source collision basename')
        labels = (name, bounds.stem)
        if any(not re.fullmatch(r'[A-Za-z0-9_-]{1,47}', v) for v in labels):
            raise ValueError('Invalid source physical binding label')
        physical = int(row['physical_key'], 16)
        collision = int(row['collision_model_key'], 16)
        if not physical or not collision:
            raise ValueError('Null source physical/model key')
        binding_rows.append((physical, struct.pack('<II48s48s', physical, collision,
                            labels[0].encode('ascii'), labels[1].encode('ascii'))))
    binding_rows.sort()
    if not 1 <= len(binding_rows) <= 256 or len({r[0] for r in binding_rows}) != len(binding_rows):
        raise ValueError('Ambiguous or unsupported physical binding catalog')
    generated['physics/vehicle-bindings.ndb'] = (
        struct.pack('<4sIII', b'NDB1', 1, len(binding_rows), 104) +
        b''.join(r[1] for r in binding_rows))

    # Validate the entire input plan before modifying the staging destination.
    manifest = []
    for name, source in sorted(planned.items()):
        rel = Path(name)
        if rel.is_absolute() or '..' in rel.parts:
            raise ValueError('Unsafe staging path ' + name)
        manifest.append({'path': name, 'bytes': source.stat().st_size,
                         'sha256': digest(source)})
    for name, data in sorted(generated.items()):
        manifest.append({'path': name, 'bytes': len(data),
                         'sha256': hashlib.sha256(data).hexdigest()})
    destination.mkdir(parents=True, exist_ok=True)
    for name, source in sorted(planned.items()):
        target = destination/name
        target.parent.mkdir(parents=True, exist_ok=True)
        if target.exists() and (target.is_symlink() or not target.is_file()):
            raise ValueError('Nonregular staging destination ' + str(target))
        expected = next(row for row in manifest if row['path'] == name)
        if target.exists() and target.stat().st_size == expected['bytes'] and digest(target) == expected['sha256']:
            continue
        pending = target.with_name(target.name+'.stage-pending')
        shutil.copyfile(source, pending)
        if digest(pending) != expected['sha256']:
            raise ValueError('Copy verification failed ' + name)
        pending.replace(target)
    for name, data in generated.items():
        target = destination/name
        target.parent.mkdir(parents=True, exist_ok=True)
        pending = target.with_name(target.name+'.stage-pending')
        pending.write_bytes(data)
        pending.replace(target)
    for row in manifest:
        if digest(destination/row['path']) != row['sha256']:
            raise ValueError('Staged validation failed ' + row['path'])
    result = {'schema': 1, 'purpose': 'private opening-career integration inputs; not a release',
              'files': sorted(manifest, key=lambda r: r['path']),
              'vehicle_ids': sorted(rows), 'normalization_provenance': origin_sources,
              'frontend_stance_provenance': stance_provenance,
              'file_count': len(manifest),
              'total_bytes': sum(row['bytes'] for row in manifest),
              'excluded': ['executables', 'player aliases and saves', 'original archives',
                           'original debug executable', 'PNG/source intermediates']}
    (destination/'integration-assets.json').write_text(json.dumps(result, indent=2)+'\n')
    return result


def main():
    project = Path(__file__).resolve().parents[1]
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--base', type=Path, default=project/'dist/v018-shipping-install/3ds/nfsmw-rockport')
    p.add_argument('--research', type=Path, default=Path('/workspace/port-research'))
    p.add_argument('--destination', type=Path,
                   default=project/'dist/career-integration-install/3ds/nfsmw-rockport')
    p.add_argument('--attributes', type=Path, help='Original USA ATTRIBUTES.BIN for actual stock frontend tire providers')
    args = p.parse_args()
    result = stage(args.base, args.research, args.destination, args.attributes)
    print(json.dumps({key: value for key, value in result.items() if key not in ('files', 'normalization_provenance', 'frontend_stance_provenance')}, indent=2))


if __name__ == '__main__':
    main()
