#!/usr/bin/env python3
"""Convert the supplied original Rockport dome and dynamic sky pixels privately.

No replacement geometry or sky images are generated. The source WSM model was
previously validated against the original stream; source hashes are pinned here.
The two player-view passes retain original ordered triangles and vertex colors.
Weather modulation, sun flare and overcast producers are separate consumers.
"""
import argparse
import hashlib
import json
import math
import os
from pathlib import Path
import struct
import subprocess
import zlib

from PIL import Image
from perf_tiling import IMAGE, tiled_rgba8
from world_streaming_scene_export import asset_crc

MODEL_SHA = '5023ea148efa967f5d8b888cb9f0c6589f0756c458bd7fc8a41008212ee49b43'
PIXELS = {
    '94d70856': '5037558740e3d97fe3f4b24ef10e1e04b9ac265d363e39fd3a350853a4c7c2e4',
    'de38d700': '57ff9cc9cdbc366385ca7cd63fb5a27837575cc27bd5ec169321979088f386c8',
    'f43b323a': 'ef712c8f231d752bcef90ae928733564379356a188a2a78d17b44391bb8d0315',
}


def sha(data):
    return hashlib.sha256(data).hexdigest()


def origin(mesh, report):
    raw = struct.pack('<4sIIf3f', b'NVO1', 1,
        struct.unpack_from('<I', mesh, 24)[0], report['normalization_half_extent'],
        *report['normalization_center_viewer'])
    return raw+struct.pack('<I', zlib.crc32(raw))


def geometry(raw):
    if sha(raw) != MODEL_SHA or raw[:4] != b'WSM1':
        raise ValueError('Original SKYDOME source identity differs')
    version, total, key, nv, ni, nb = struct.unpack_from('<6I', raw, 4)
    vo, io, bo, no = struct.unpack_from('<4I', raw, 36)
    if (version, total, key, nv, ni, nb) != (1, len(raw), 0xbe43edbb, 135, 528, 15):
        raise ValueError('Unexpected original dome layout')
    if struct.unpack_from('<I', raw, 56)[0] != asset_crc(raw, 56):
        raise ValueError('Original dome CRC differs')
    vertices = [struct.unpack_from('<3f2h4B', raw, vo+i*20) for i in range(nv)]
    indices = struct.unpack_from('<'+str(ni)+'H', raw, io)
    if any(i >= nv for i in indices):
        raise ValueError('Dome index outside vertices')
    batches = [struct.unpack_from('<3I', raw, bo+i*36) for i in range(nb)]
    cursor = 0
    for first, count, texture in batches:
        if first != cursor or not count or count % 3 or count > ni-first or texture not in (0x94d70856, 0xde38d700):
            raise ValueError('Unexpected original dome draw/material ordering')
        cursor += count
    if cursor != ni:
        raise ValueError('Incomplete original dome draws')
    viewer = [(v[0], v[2], -v[1]) for v in vertices]
    bounds = [[min(v[a] for v in viewer) for a in range(3)],
              [max(v[a] for v in viewer) for a in range(3)]]
    center = [(bounds[0][a]+bounds[1][a])*.5 for a in range(3)]
    half = max(bounds[1][a]-bounds[0][a] for a in range(3))*.5
    if not math.isfinite(half) or half <= 0:
        raise ValueError('Invalid source dome extent')
    return vertices, indices, batches, bounds, center, half


def pack(raw, textures, blue):
    vertices, indices, batches, bounds, center, half = geometry(raw)
    substitute = {0x94d70856: 'f43b323a' if blue else '94d70856', 0xde38d700: 'de38d700'}
    keys = sorted(set(substitute.values()))
    records = []
    for key in keys:
        t = textures[key]
        records.append((int(key, 16), t['width'], t['height'], t['flags']))
    draws = [(first, count, keys.index(substitute[key]), 0) for first, count, key in batches]
    result = []
    for index in indices:
        x, y, z, u, v, r, g, b, _ = vertices[index]
        position = [(q-center[a])/half for a, q in enumerate((x, z, -y))]
        # Source world strips contain no normal stream. Sky is unlit; this
        # explicit unused unit normal satisfies the existing NFM contract.
        result.append((*position, 0., 1., 0., u/4096, v/4096, r/255, g/255, b/255, 1.))
    payload = b''.join(struct.pack('<4I', *r) for r in records)
    payload += b''.join(struct.pack('<4I', *d) for d in draws)
    payload += b''.join(struct.pack('<12f', *v) for v in result)
    packed = struct.pack('<4s7I', b'NFM1', 2, len(result), len(draws), len(keys), len(payload), zlib.crc32(payload), 0)+payload
    return packed, dict(vertices=len(result), triangles=len(result)//3, batches=len(draws),
        textures=keys, source_bounds_viewer=bounds, normalization_center_viewer=center,
        normalization_half_extent=half, restore_viewer_position='NFM.position * half_extent + center',
        source_to_viewer='(sourceX, sourceZ, -sourceY)', source_header_matrix_applied=False,
        source_vertex_rgb_preserved=True, source_night_alpha_not_used_as_opacity=True,
        source_player_pass_scale=1.1 if blue else 1., nfm_sha256=sha(packed))


def build(model, texture_dir, output, convert=True):
    if output.exists():
        raise ValueError('Use a new private output directory')
    raw = model.read_bytes()
    geometry(raw)
    manifest = json.loads((texture_dir/'manifest.json').read_text())
    rows = {r['hash']: r for r in manifest if r['hash'] in PIXELS}
    if set(rows) != set(PIXELS):
        raise ValueError('Missing actual midday sky pixels')
    texture_rows = {}
    images = {}
    for key, row in rows.items():
        path = texture_dir/row['png']
        if path.resolve().parent != texture_dir.resolve():
            raise ValueError('Unexpected source image path')
        image = Image.open(path).convert('RGBA')
        if sha(image.tobytes()) != PIXELS[key] or row['rgba_sha256'] != PIXELS[key] or image.size != (row['width'], row['height']):
            raise ValueError('Actual source pixels differ '+key)
        histogram = image.getchannel('A').histogram()
        flags = (1 if sum(histogram[1:255]) else 0) | (2 if sum(histogram[:255]) else 0)
        texture_rows[key] = dict(row, flags=flags, native_file='textures/'+key+'.t3x')
        images[key] = image
    packed = {name: pack(raw, texture_rows, name == 'sky-blue') for name in ('sky-blue', 'sky-clouds')}
    output.mkdir(parents=True)
    texout = output/'textures';texout.mkdir()
    for key, image in images.items():
        image.save(texout/(key+'.png'))
    for name, (data, report) in packed.items():
        (output/(name+'.nfm')).write_bytes(data)
        (output/(name+'.origin')).write_bytes(origin(data, report))
    native_rows = []
    if convert:
        if ',' in str(texout.resolve()):
            raise ValueError('Output path contains unsupported Docker mount comma')
        env = os.environ.copy()
        for key in ('DOCKER_HOST', 'DOCKER_CONTEXT', 'DOCKER_TLS', 'DOCKER_TLS_VERIFY', 'DOCKER_CERT_PATH'):
            env.pop(key, None)
        script = ('set -e; for p in /sky/*.png; do '
                  'tex3ds -f rgba8 -z none -r -o "${p%.png}.raw" "$p"; '
                  'tex3ds -f rgba8 -z none -o "${p%.png}.t3x" "$p"; done')
        subprocess.run(['docker', '--host=unix:///var/run/docker.sock', 'run', '--rm', '--network', 'none',
            '--user', f'{os.getuid()}:{os.getgid()}', '--mount', f'type=bind,src={texout.resolve()},dst=/sky',
            IMAGE, 'bash', '-lc', script], env=env, check=True)
        for key, image in images.items():
            expected = tiled_rgba8(image.tobytes(), image.width, image.height)
            rawtex = (texout/(key+'.raw')).read_bytes();native = (texout/(key+'.t3x')).read_bytes()
            if len(rawtex) != 4+len(expected) or rawtex[0] or int.from_bytes(rawtex[1:4], 'little') != len(expected) or rawtex[4:] != expected or not native.endswith(rawtex):
                raise ValueError('Pinned SDK texels differ '+key)
            native_rows.append(dict(hash=key, gpu_bytes=len(expected), gpu_sha256=sha(expected), t3x_sha256=sha(native)))
    report = dict(schema=1, source_model_sha256=MODEL_SHA,
        source_texture_bundle='GLOBAL\\DYNTEX.BIN at archive1 offset266086400',
        source_texture_manifest_sha256=sha((texture_dir/'manifest.json').read_bytes()),
        passes={name: report for name, (_, report) in packed.items()}, textures=texture_rows,
        source_anchors=dict(loader='NotifySkyLoader802d83bc', layer_draw='StuffSkyLayer802d8590',
            ordered_layers='eRenderSky80104608', substitution='ReplaceSkyTextures802d84e4',
            color_modulation='GetLayerMod802d8b30', initial_texture_requests='InitSkyHash802d828c'),
        native_conversion_verified=convert, sdk_image=IMAGE if convert else None, native_textures=native_rows,
        limits=['Actual midday geometry/pixels and initial two-layer substitution only; weather/overcast producers not reconstructed',
                'Camera-centered source transform uses source pass scales; no world placement/header transform is baked',
                'Source sun flare, visibility, reflection pass and dynamic color modulation remain separate rendering consumers',
                'NFM stores f32 normalized coordinates; un-normalization has ordinary f32 rounding'])
    (output/'scene.json').write_text(json.dumps(report, indent=2)+'\n')
    return report


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--model', type=Path, required=True)
    parser.add_argument('--textures', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--no-native', action='store_true')
    args = parser.parse_args()
    result = build(args.model, args.textures, args.output, not args.no_native)
    print(json.dumps(dict(output=str(args.output), passes=list(result['passes']), native_conversion_verified=result['native_conversion_verified'])))
