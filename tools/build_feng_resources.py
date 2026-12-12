#!/usr/bin/env python3
"""Convert supplied original FEng image/font atlas pixels, without new art.

Private inputs and outputs must remain outside source Git. This converts only
texture pixels; it does not implement a renderer, FEng bindings, font metrics,
localization or dynamic icon assignment. Unresolved requests remain explicit.
"""
import argparse
from collections import Counter
import hashlib
import json
from pathlib import Path
import struct
import zlib

from frontend_fng_layout import parse_package
from material_recovery_vehicle import texture_hash
from nfs_tpk import parse as parse_textures
from perf_tiling import tiled_rgba8

SOURCE_SHA256 = {
    'GLOBALA': '980351c79b54ea5f4f4d368a0a4e542b44a74f30c48386c1b60858a4fe5e50e2',
    'GLOBALB': 'b1329f35739503b13cff4838766f511b1f5e8fec28d37112da9efbc63cb0438a',
    'FRONTB': 'bc3c7c33d8b2620deaa5506da8c43c7cecd6fa5ea3d3f369d8baf4bbee753920',
}
HEADER_BYTES = 128
LAYOUT_PICA_RGBA8 = 1
MAX_SIDE = 1024
MAX_RESOURCE_BYTES = HEADER_BYTES + MAX_SIDE*MAX_SIDE*4


def sha(data):
    return hashlib.sha256(data).hexdigest()


def resource_key(filename):
    """Original uppercase basename hash, independent of truncated TPK labels."""
    leaf = filename.replace('\\', '/').rsplit('/', 1)[-1]
    stem = leaf.rsplit('.', 1)[0].upper()
    if not stem or '\0' in stem:
        raise ValueError('Resource filename has no usable basename')
    return texture_hash(stem)


def dimensions(width, height):
    if not (isinstance(width, int) and isinstance(height, int) and
            8 <= width <= MAX_SIDE and 8 <= height <= MAX_SIDE and
            not width & (width-1) and not height & (height-1)):
        raise ValueError('NFR1 requires unchanged native power-of-two 8..1024 dimensions')


def inverse_tiled_rgba8(gpu, width, height):
    """Independent tile/Morton deinterleave; never calls the forward packer."""
    dimensions(width, height)
    if len(gpu) != width*height*4:
        raise ValueError('GPU pixel payload size differs')
    rgba = bytearray(len(gpu))
    tile_columns = width//8
    for tile in range(width*height//64):
        tile_x, tile_y = (tile % tile_columns)*8, (tile//tile_columns)*8
        for morton in range(64):
            x = tile_x + sum(((morton >> (2*bit)) & 1) << bit for bit in range(3))
            y = tile_y + sum(((morton >> (2*bit+1)) & 1) << bit for bit in range(3))
            source = (tile*64+morton)*4
            target = (y*width+x)*4
            a, b, g, r = gpu[source:source+4]
            rgba[target:target+4] = bytes((r, g, b, a))
    return bytes(rgba)


def make_resource(texture, source_digest):
    width, height = texture['width'], texture['height']
    dimensions(width, height)
    rgba = bytes(texture['rgba'])
    if len(rgba) != width*height*4:
        raise ValueError('Decoded source RGBA size differs')
    key = int(texture['hash'], 16)
    if not 0 <= key <= 0xffffffff:
        raise ValueError('Texture key outside u32')
    source_hash = bytes.fromhex(source_digest)
    if len(source_hash) != 32:
        raise ValueError('Source digest must be SHA256')
    alpha, blend = texture['alpha_test_mode'], texture['blend_mode']
    if not 0 <= alpha <= 255 or not 0 <= blend <= 255:
        raise ValueError('Source alpha/blend metadata outside original byte fields')
    gpu = tiled_rgba8(rgba, width, height, zero_transparent_rgb=False)
    # This comparison is exhaustive, including original RGB below zero alpha.
    if inverse_tiled_rgba8(gpu, width, height) != rgba:
        raise AssertionError('GPU conversion changed original pixels')
    output = bytearray(HEADER_BYTES)+gpu
    struct.pack_into('<4s11I', output, 0, b'NFR1', 1, len(output), 0,
                     key, width, height, LAYOUT_PICA_RGBA8, HEADER_BYTES, len(gpu), alpha, blend)
    output[48:80] = source_hash
    output[80:112] = hashlib.sha256(rgba).digest()
    struct.pack_into('<I', output, 12, zlib.crc32(output[16:]))
    return bytes(output)


def inspect_resource(data):
    """Validate file and independently recover every original decoded texel."""
    if not HEADER_BYTES <= len(data) <= MAX_RESOURCE_BYTES or data[:4] != b'NFR1':
        raise ValueError('Invalid NFR1 header/size')
    version, total, crc, key, width, height, layout, offset, size, alpha, blend = struct.unpack_from('<11I', data, 4)
    dimensions(width, height)
    if (version != 1 or total != len(data) or layout != LAYOUT_PICA_RGBA8 or
            offset != HEADER_BYTES or size != width*height*4 or total != offset+size or
            alpha > 255 or blend > 255 or any(data[112:128]) or
            zlib.crc32(data[16:]) != crc):
        raise ValueError('Invalid NFR1 layout/bounds/CRC')
    rgba = inverse_tiled_rgba8(data[offset:], width, height)
    if hashlib.sha256(rgba).digest() != data[80:112]:
        raise ValueError('NFR1 original RGBA digest differs')
    return {'texture_hash': f'{key:08x}', 'width': width, 'height': height,
            'layout': layout, 'alpha_test_mode': alpha, 'blend_mode': blend,
            'source_archive_sha256': data[48:80].hex(), 'rgba_sha256': sha(rgba),
            'gpu_sha256': sha(data[offset:]), 'rgba': rgba}


def texture_identity(texture):
    return (texture['width'], texture['height'], sha(texture['rgba']),
            texture['alpha_test_mode'], texture['blend_mode'])


def resolve_request(request, textures):
    """Retain original package index/ID even though neither is a texture key."""
    result = dict(request)
    kind = request['type']
    if kind == 7:
        result.update(status='unresolved', reason='dynamic_multi_texture_resource')
        return result
    if kind not in (1, 2):
        result.update(status='unresolved', reason='resource_type_not_image_or_font_atlas')
        return result
    key = resource_key(request['filename'])
    result['texture_hash'] = f'{key:08x}'
    candidates = textures.get(key, [])
    if not candidates:
        result.update(status='unresolved', reason='texture_absent_from_supplied_source_set')
    elif len({texture_identity(t) for t in candidates}) != 1:
        result.update(status='unresolved', reason='conflicting_original_texture_candidates',
                      source_candidates=[t['source'] for t in candidates])
    else:
        result.update(status='converted', file=f'resources/{key:08x}.nfr',
                      source_candidates=[t['source'] for t in candidates])
        if kind == 2:
            result['font_metrics'] = 'not_converted; atlas pixels only'
    return result


def write_identical(path, data):
    if path.exists():
        if path.read_bytes() != data:
            raise ValueError('Refusing to overwrite differing output: '+str(path))
    else:
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)


def load_packages(directory, selected=(), inventory=None):
    expected = None
    if inventory:
        expected = {p['name']: p['decoded_sha256'] for p in json.loads(inventory.read_text())['packages']}
    names = sorted(set(selected) if selected else expected.keys() if expected else
                   (p.name for p in directory.glob('*.fng')))
    if not names or len(names) > 1024:
        raise ValueError('Expected 1..1024 original FNG input names')
    packages, seen = [], set()
    for name in names:
        if Path(name).name != name or '\\' in name:
            raise ValueError('Expected a local FNG filename')
        path = directory/name
        if path.stat().st_size > 64*1024*1024:
            raise ValueError('Decoded FNG exceeds parser bound')
        raw = path.read_bytes()
        if expected is not None and (name not in expected or sha(raw) != expected[name]):
            raise ValueError('FNG differs from inventory: '+name)
        package = parse_package(raw)
        if package['source_sha256'] not in seen:
            packages.append(package)
            seen.add(package['source_sha256'])
    return packages


def build(packages, source_paths, output, extra_textures=()):
    """Build original-only pixel files and explicit per-package binding manifest."""
    wanted = {resource_key(r['filename']) for p in packages for r in p['resources'] if r['type'] in (1, 2)}
    extras = [{'index': i, 'id': 0, 'filename': n, 'type': 1,
               'role': 'explicit_original_runtime_texture_request'} for i, n in enumerate(extra_textures)]
    wanted.update(resource_key(r['filename']) for r in extras)
    textures, sources = {}, {}
    for label in ('GLOBALA', 'GLOBALB', 'FRONTB'):
        raw = source_paths[label].read_bytes()
        digest = sha(raw)
        if digest != SOURCE_SHA256[label]:
            raise ValueError('Supplied original archive identity differs: '+label)
        sources[label] = digest
        for texture in parse_textures(raw, wanted_hashes={f'{k:08x}' for k in wanted}):
            texture['source'] = label
            texture['source_sha256'] = digest
            textures.setdefault(int(texture['hash'], 16), []).append(texture)
    bindings = [{'name': p['name'], 'decoded_fng_sha256': p['source_sha256'],
                 'resources': [resolve_request(r, textures) for r in p['resources']]}
                for p in packages]
    extra_bindings = [resolve_request(r, textures) for r in extras]
    requests = [r for p in bindings for r in p['resources']]+extra_bindings
    keys = sorted({int(r['texture_hash'], 16) for r in requests if r['status'] == 'converted'})
    files, pixels = [], 0
    for key in keys:
        texture = textures[key][0]  # Equivalent decoded candidates only.
        try:
            data = make_resource(texture, texture['source_sha256'])
        except ValueError as exc:
            for binding in requests:
                if binding.get('texture_hash') == f'{key:08x}':
                    binding.update(status='unresolved', reason='unsupported_native_pixel_dimensions_or_metadata', detail=str(exc))
                    binding.pop('file', None)
            continue
        verified = inspect_resource(data)
        if verified.pop('rgba') != texture['rgba']:
            raise AssertionError('Original source pixel verification failed')
        filename = f'resources/{key:08x}.nfr'
        write_identical(output/filename, data)
        count = texture['width']*texture['height']
        pixels += count
        files.append({'file': filename, 'bytes': len(data), 'sha256': sha(data),
                      'source': texture['source'], 'source_record_name': texture['name'],
                      'native_gx_format': texture['native_format'],
                      'independently_compared_texels': count, **verified})
    unresolved = [dict(package=p['name'], index=r['index'], filename=r['filename'], reason=r['reason'])
                  for p in bindings for r in p['resources'] if r['status'] != 'converted']
    report = {'schema': 1, 'format': 'NFR1', 'source_sha256': sources,
              'packages': bindings, 'extra_original_textures': extra_bindings,
              'files': files, 'unresolved': unresolved,
              'unresolved_reasons': dict(Counter(r['reason'] for r in unresolved)),
              'verification': {'independent_inverse_texels': pixels,
                               'source_rgba_mismatches': 0, 'resized_textures': 0,
                               'transparent_rgb_preserved': True, 'new_artwork': False},
              'limits': ['Pixel conversion only; no native renderer, menu state or script execution.',
                         'Font atlas pixels only; font metrics, kerning and localization are separate.',
                         'Dynamic multi-texture placeholders and absent resources remain unresolved.',
                         'Original alpha/blend metadata retained; correct GPU render policy is separate.',
                         'No real-hardware performance or rendering fidelity is established.']}
    write_identical(output/'manifest.json', (json.dumps(report, indent=2, allow_nan=False)+'\n').encode())
    return report


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--packages', type=Path, required=True)
    p.add_argument('--inventory', type=Path)
    p.add_argument('--package', action='append', default=[], help='Original filename; omitted selects all inventory packages')
    p.add_argument('--extra-texture', action='append', default=[], help='Original texture name set by recovered menu code')
    for label in ('globala', 'globalb', 'frontb'):
        p.add_argument('--'+label, type=Path, required=True)
    p.add_argument('--output', type=Path, required=True)
    a = p.parse_args()
    packages = load_packages(a.packages, a.package, a.inventory)
    sources = {label: getattr(a, label.lower()) for label in SOURCE_SHA256}
    report = build(packages, sources, a.output, a.extra_texture)
    print(json.dumps({'packages': len(report['packages']), 'files': len(report['files']),
                      'unresolved_reasons': report['unresolved_reasons'],
                      'verification': report['verification']}))


if __name__ == '__main__':
    main()
