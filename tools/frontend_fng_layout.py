#!/usr/bin/env python3
"""Bounded, read-only original FEng package layout/script extraction.

Input is a decoded FNG (not its JDLZ/HUFF archive). Output contains private
original content: keep it outside source Git. This is not a FEng renderer or
script/event interpreter. Definitions follow the recovered FEPackageReader,
FEObject, FETypeNode and FETypes; original runtime behavior still needs checks.
"""
import argparse
from collections import Counter
import hashlib
import json
import math
from pathlib import Path
import struct

MAX_BYTES = 64 * 1024 * 1024
MAX_ITEMS = 65536
NESTED = 0x80000000
INIT = 0x001744b3
OBJECT_TYPES = ('none', 'image', 'string', 'model', 'list', 'group',
                'code_list', 'movie', 'effect', 'colored_image',
                'anim_image', 'simple_image', 'multi_image')
PARAM_TYPES = ('bool', 'int', 'float', 'vector2', 'vector3', 'quaternion', 'color_bgra')
PARAM_SIZES = (4, 4, 4, 8, 12, 16, 16)
FIELDS = {0: 'color_bgra', 16: 'pivot', 28: 'position', 40: 'rotation_xyzw',
          56: 'size', 68: 'upper_left', 76: 'lower_right'}


class FngError(ValueError):
    """Malformed or structurally unsupported input, with bounded failure."""


def fail(message, offset):
    raise FngError(f'{message} at 0x{offset:x}')


def require_size(data, size, offset):
    if len(data) != size:
        fail(f'expected {size} bytes, got {len(data)}', offset)


def scalar(data, offset, signed=False):
    require_size(data, 4, offset)
    return int.from_bytes(data, 'little', signed=signed)


def cstring(data, offset=0, context=0):
    if not 0 <= offset < len(data):
        fail('string offset outside table', context)
    end = data.find(b'\0', offset)
    if end < 0:
        fail('unterminated string', context + offset)
    try:
        return data[offset:end].decode('ascii')
    except UnicodeDecodeError:
        fail('non-ASCII identifier', context + offset)


def floats(data, offset):
    if len(data) % 4:
        fail('unaligned float vector', offset)
    values = list(struct.unpack('<' + 'f' * (len(data)//4), data))
    if not all(math.isfinite(v) for v in values):
        fail('nonfinite float', offset)
    return values


def chunks(data, start, end):
    """Yield immediate children; every length is checked against its parent."""
    cursor, count = start, 0
    while cursor < end:
        count += 1
        if count > MAX_ITEMS or end - cursor < 8:
            fail('chunk count limit or truncated header', cursor)
        ident, size = struct.unpack_from('<II', data, cursor)
        if size > end - cursor - 8:
            fail('chunk escapes parent', cursor)
        label = (ident & ~NESTED).to_bytes(4, 'little').decode('ascii', 'replace')
        yield {'id': ident, 'name': label, 'offset': cursor,
               'start': cursor+8, 'end': cursor+8+size, 'nested': bool(ident & NESTED)}
        cursor += size+8


def children(data, chunk):
    if not chunk['nested']:
        fail('expected nested chunk', chunk['offset'])
    return list(chunks(data, chunk['start'], chunk['end']))


def chunk_data(data, chunk):
    return data[chunk['start']:chunk['end']]


def tags(data, start, end):
    cursor, count = start, 0
    while cursor < end:
        count += 1
        if count > MAX_ITEMS or end-cursor < 4:
            fail('tag count limit or truncated header', cursor)
        ident, size = struct.unpack_from('<HH', data, cursor)
        if size > end-cursor-4:
            fail('tag escapes chunk', cursor)
        label = ident.to_bytes(2, 'little').decode('ascii', 'replace')
        yield label, data[cursor+4:cursor+4+size], cursor
        cursor += size+4


def unique(parts, name, required=True):
    found = [c for c in parts if c['name'] == name]
    if len(found) != 1 and (found or required):
        raise FngError(f'expected one {name} chunk, got {len(found)}')
    return found[0] if found else None


def raw_tag(name, payload, offset):
    return {'tag': name, 'offset': offset, 'payload_hex': payload.hex()}


def static_state(payload, offset):
    if len(payload) < 68 or len(payload) % 4:
        fail('static FEObjData must contain aligned 68-byte base', offset)
    bgra = struct.unpack_from('<4i', payload)
    result = {'color_bgra': list(bgra), 'pivot': floats(payload[16:28], offset+16),
              'position': floats(payload[28:40], offset+28),
              'rotation_xyzw': floats(payload[40:56], offset+40),
              'size': floats(payload[56:68], offset+56), 'raw_hex': payload.hex()}
    # Image-derived object data begin with FEImageData's UV endpoints. Some
    # other object types have larger data too; interpretation is caller-owned.
    return result


def key_value(payload, track, offset):
    size, kind = track['parameter_size'], track['parameter_type']
    require_size(payload, size, offset)
    result = {'raw_hex': payload.hex()}
    if kind < len(PARAM_SIZES) and size == PARAM_SIZES[kind]:
        if kind in (0, 1, 6):
            result['value'] = list(struct.unpack('<'+'i'*(size//4), payload))
        else:
            result['value'] = floats(payload, offset)
    else:
        result['unsupported'] = 'unknown parameter type/size pair'
    return result


def parse_script(data, chunk, data_size):
    script, track, running_offset = None, None, 0
    unsupported = []
    for name, payload, offset in tags(data, chunk['start'], chunk['end']):
        if name == 'Sh':
            if script is not None:
                fail('multiple script headers in one Scrp', offset)
            require_size(payload, 16, offset)
            ident, length, flags, count = struct.unpack('<IiIi', payload)
            if not 0 <= count <= MAX_ITEMS or length < 0:
                fail('invalid script length/track count', offset)
            script = {'id': ident, 'length_time_units': length, 'flags': flags,
                      'declared_track_count': count, 'is_init': ident == INIT,
                      'tracks': [], 'events': [], 'unsupported': unsupported}
        elif script is None:
            # The supplied stripped files use Sh first. Unstripped names and
            # inherited SI/Ti patches need a library-aware reader; fail clearly.
            fail('script header must precede fields (library patches unsupported)', offset)
        elif name == 'FI':
            require_size(payload, 8, offset)
            kind, size, interpolation, action, length = struct.unpack('<4BI', payload)
            if not size or size > 16 or size % 4:
                fail('invalid key parameter size', offset)
            track = {'parameter_type': kind,
                     'parameter_name': PARAM_TYPES[kind] if kind < len(PARAM_TYPES) else 'unknown',
                     'parameter_size': size, 'interpolation': interpolation,
                     'action': action, 'length_time_units': length,
                     'offset_bytes': running_offset, 'keys': []}
            if interpolation not in (0, 1, 3):
                unsupported.append(f'interpolation {interpolation} is not executed by FEKeyInterp')
            script['tracks'].append(track)
            if len(script['tracks']) > script['declared_track_count']:
                fail('more fields than declared tracks', offset)
            running_offset += size
        elif name == 'To':
            if track is None:
                fail('track offset without field', offset)
            require_size(payload, 4, offset)
            # Original 8018dc94 loads an UNSWAPPED big-endian halfword,
            # shifts >>8 and stores the first payload byte as LongOffset.
            # The recovered UNSOLVED reader's swapped Getu16 is inaccurate.
            track['offset_bytes'] = payload[0]*4
        elif name == 'Kd':
            if track is None:
                fail('key data without field', offset)
            stride = track['parameter_size']+4
            if not payload or len(payload) % stride:
                fail('empty or partial key record', offset)
            if track['keys']:
                fail('multiple Kd records for one field', offset)
            for cursor in range(0, len(payload), stride):
                stamp = struct.unpack_from('<i', payload, cursor)[0]
                track['keys'].append({'time_units': stamp, **key_value(
                    payload[cursor+4:cursor+stride], track, offset+4+cursor)})
        elif name == 'Sc':
            script['chain_to_id'] = scalar(payload, offset)
        elif name == 'EV':
            if len(payload) % 12:
                fail('partial script event', offset)
            script['events'] += [{'event_id': e, 'target': t, 'time_units': s}
                                 for e, t, s in struct.iter_unpack('<III', payload)]
        else:
            unsupported.append(raw_tag(name, payload, offset))
    if script is None:
        fail('empty script', chunk['offset'])
    if len(script['tracks']) != script['declared_track_count']:
        fail('script track count differs', chunk['offset'])
    for track in script['tracks']:
        if track['offset_bytes']+track['parameter_size'] > data_size:
            fail('key field escapes object data', chunk['offset'])
        track['field'] = FIELDS.get(track['offset_bytes'], 'type_specific')
        if not track['keys']:
            fail('field has no key data', chunk['offset'])
    return script


def parse_object(data, chunk, type_sizes):
    parts = children(data, chunk)
    obj_data = unique(parts, 'ObjD')
    result = {'offset': chunk['offset'], 'parent_guid': None,
              'scripts': [], 'unknown_tags': [], 'deferred_chunks': []}
    scalar_tags = {'Ot': 'type', 'Oh': 'name_hash', 'PA': 'parent_guid',
                   'If': 'image_flags', 'Sb': 'string_buffer_length',
                   'Sj': 'string_justification', 'Sl': 'string_leading',
                   'Sw': 'string_max_width', 'SH': 'string_label_hash'}
    for name, payload, offset in tags(data, obj_data['start'], obj_data['end']):
        if name in scalar_tags:
            result[scalar_tags[name]] = scalar(payload, offset)
        elif name == 'OP':
            require_size(payload, 16, offset)
            result.update(zip(('guid', 'name_hash', 'flags', 'resource_index'), struct.unpack('<4I', payload)))
        elif name == 'SA':
            result['static'] = static_state(payload, offset)
        elif name in ('On', 'SL'):
            result['name' if name == 'On' else 'string_label'] = cstring(payload, context=offset)
        elif name == 'St':
            if len(payload) % 2 or not payload.endswith(b'\0\0'):
                fail('unterminated/unaligned UTF16 string', offset)
            try:
                result['string_text'] = payload.decode('utf-16-le').split('\0', 1)[0]
            except UnicodeDecodeError:
                fail('invalid UTF16 string', offset)
        elif name in ('M1', 'M2', 'M3', 'Ma', 'Mb', 'Mc'):
            result.setdefault('multi_image', {})[name] = scalar(payload, offset)
        else:
            result['unknown_tags'].append(raw_tag(name, payload, offset))
    if any(key not in result for key in ('type', 'guid', 'flags', 'resource_index', 'static')):
        fail('missing required object fields', chunk['offset'])
    kind = result['type']
    result['type_name'] = OBJECT_TYPES[kind] if kind < len(OBJECT_TYPES) else 'user'
    if kind not in type_sizes:
        fail('object type absent from TypS', chunk['offset'])
    size = type_sizes[kind]
    if len(bytes.fromhex(result['static']['raw_hex'])) != size:
        fail('static state differs from type size', chunk['offset'])
    if kind in (1, 9, 10, 12) and size >= 84:
        raw = bytes.fromhex(result['static']['raw_hex'])
        result['static']['upper_left'] = floats(raw[68:76], chunk['offset'])
        result['static']['lower_right'] = floats(raw[76:84], chunk['offset'])
    for part in parts:
        if part['name'] == 'Scrp':
            result['scripts'].append(parse_script(data, part, size))
        elif part['name'] != 'ObjD':
            result['deferred_chunks'].append({'name': part['name'], 'offset': part['offset'],
                                             'payload_hex': chunk_data(data, part).hex()})
    return result


def parse_package(data):
    """Extract one bounded stripped FNG; never interpret attachments as code."""
    if not 8 <= len(data) <= MAX_BYTES:
        raise FngError('package size outside supported bounds')
    roots = list(chunks(data, 0, len(data)))
    if len(roots) != 1 or roots[0]['id'] != 0xe76e4546:
        raise FngError('expected one FEng root')
    parts = children(data, roots[0])
    head = unique(parts, 'PkHd')
    payload = chunk_data(data, head)
    if len(payload) < 24:
        fail('short package header', head['offset'])
    version, flags, resources, objects, name_len, path_len = struct.unpack_from('<6I', payload)
    if version != 0x20000 or not name_len or not path_len or 24+name_len+path_len > len(payload):
        fail('unsupported version or invalid header string lengths', head['offset'])
    name = cstring(payload[24:24+name_len], context=head['start']+24)
    filename = cstring(payload[24+name_len:24+name_len+path_len], context=head['start']+24+name_len)
    ts = unique(parts, 'TypS')
    payload = chunk_data(data, ts)
    if len(payload) % 8:
        fail('partial type size record', ts['offset'])
    type_sizes = dict(struct.iter_unpack('<II', payload))
    if len(type_sizes) != len(payload)//8 or any(n < 68 or n > 4096 for n in type_sizes.values()):
        fail('duplicate or invalid type size', ts['offset'])
    res_parts = children(data, unique(parts, 'ResL'))
    names = chunk_data(data, unique(res_parts, 'RsNm'))
    request_chunk = unique(res_parts, 'RsRq')
    payload = chunk_data(data, request_chunk)
    if len(payload) < 4:
        fail('missing resource request count', request_chunk['offset'])
    count = struct.unpack_from('<I', payload)[0]
    if count > MAX_ITEMS or len(payload) != 4+count*24:
        fail('invalid resource request count/size', request_chunk['offset'])
    requests = []
    for index, row in enumerate(struct.iter_unpack('<6I', payload[4:])):
        ident, offset, kind, rflags, handle, user = row
        requests.append({'index': index, 'id': ident, 'filename': cstring(names, offset, request_chunk['offset']),
                         'type': kind, 'flags': rflags, 'handle': handle, 'user_param': user})
    object_parts = children(data, unique(parts, 'ObjL'))
    button_chunk = unique(object_parts, 'Butn')
    button_count = scalar(chunk_data(data, button_chunk), button_chunk['start'])
    parsed_objects = [parse_object(data, c, type_sizes) for c in object_parts if c['name'] == 'FObj']
    seen = {}
    for obj in parsed_objects:
        guid, parent = obj['guid'], obj['parent_guid']
        if guid in seen:
            fail('duplicate object GUID', obj['offset'])
        if parent is not None and (parent not in seen or seen[parent]['type'] != 5):
            fail('parent must be an earlier group', obj['offset'])
        if obj['resource_index'] != 0xffff and obj['resource_index'] >= count:
            fail('resource index outside request table', obj['offset'])
        seen[guid] = obj
    if resources != count or objects != sum(o['parent_guid'] is None for o in parsed_objects):
        fail('header resource/root-object count differs', head['offset'])
    deferred = [{'name': c['name'], 'offset': c['offset'], 'payload_hex': chunk_data(data, c).hex()}
                for c in parts if c['name'] not in ('PkHd', 'TypS', 'ResL', 'ObjL')]
    unknown_children = [c['name'] for c in object_parts if c['name'] not in ('Butn', 'FObj')]
    return {'schema': 1, 'source_sha256': hashlib.sha256(data).hexdigest(),
            'time_units_per_second': 1200,
            'time_unit': 'original cFEng::Service truncates f32(RealTimeElapsed*1200)',
            'bytes': len(data), 'name': name, 'filename': filename, 'version': version,
            'flags': flags, 'declared_resource_count': resources,
            'declared_object_count': objects, 'button_count': button_count,
            'type_sizes': type_sizes, 'resources': requests, 'objects': parsed_objects,
            'deferred_chunks': deferred, 'unknown_object_children': unknown_children,
            'unknown_resource_children': [c['name'] for c in res_parts
                                          if c['name'] not in ('RsNm', 'RsRq')],
            'limits': ['Static state is not the INIT-evaluated or final rendered state.',
                       'Scripts, events, callbacks, localization and inherited library objects are not executed.',
                       'No renderer, new artwork, layout estimation or guessed visibility is produced.']}


def summary(package):
    objs = package['objects']
    scripts = [s for o in objs for s in o['scripts']]
    tracks = [t for s in scripts for t in s['tracks']]
    return {'name': package['name'], 'source_sha256': package['source_sha256'],
            'bytes': package['bytes'], 'resources': len(package['resources']),
            'objects': len(objs), 'root_objects': sum(o['parent_guid'] is None for o in objs),
            'declared_object_count': package['declared_object_count'],
            'scripts': len(scripts), 'tracks': len(tracks),
            'keys': sum(len(t['keys']) for t in tracks),
            'events': sum(len(s['events']) for s in scripts),
            'object_types': dict(Counter(o['type_name'] for o in objs)),
            'unsupported_script_items': sum(len(s['unsupported']) for s in scripts),
            'unknown_object_tags': sum(len(o['unknown_tags']) for o in objs),
            'library_objects': sum(bool(o['flags'] & (1 << 20)) for o in objs)}


def verify_original_offsets(dol):
    """Execute the actual original To load/shift/store, without patched code."""
    from vehicle_dol import DolImage
    from unicorn import Uc, UC_ARCH_PPC, UC_MODE_PPC32, UC_MODE_BIG_ENDIAN, ppc_const as r
    source = dol.read_bytes()
    expected = '33c5eae699f871beac059b6932475cad5e9f610bb2b2298e046d043757b94166'
    if hashlib.sha256(source).hexdigest() != expected:
        raise FngError('original offset oracle requires pinned USA GameCube DOL')
    image = DolImage(source)
    if image.f32(0x803e1374) != 1200.0:
        raise FngError('original FEng service timebase differs')
    machine = Uc(UC_ARCH_PPC, UC_MODE_PPC32 | UC_MODE_BIG_ENDIAN)
    machine.mem_map(0x8018d000, 0x1000)
    machine.mem_write(0x8018dc94, image.read(0x8018dc94, 12))
    machine.mem_map(0x60000000, 0x1000)
    cases = 0
    for first in range(256):
        for second in (0, 0x7f, 0x80, 0xff):
            machine.mem_write(0x60000000, b'To\4\0'+bytes((first, second, 0xa5, 0x5a)))
            machine.mem_write(0x60000100, b'\xcc'*16)
            machine.reg_write(r.UC_PPC_REG_28, 0x60000000)
            machine.reg_write(r.UC_PPC_REG_21, 0x60000100)
            machine.emu_start(0x8018dc94, 0x8018dca0, count=3)
            actual = bytes(machine.mem_read(0x60000100, 16))
            if actual != b'\xcc'*7+bytes((first,))+b'\xcc'*8:
                raise AssertionError((first, second, actual.hex()))
            cases += 1
    return {'dol_sha256': expected, 'fragment': '8018dc94..8018dca0',
            'cases': cases, 'mismatches': 0,
            'service': '8013400c', 'timebase_constant': '803e1374',
            'time_units_per_second': image.f32(0x803e1374),
            'conclusion': 'To stores first payload byte in LongOffset; not swapped-u16 >> 8'}


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('input', type=Path, help='One decoded FNG or directory of decoded FNGs')
    p.add_argument('output', type=Path, help='Private output file or directory')
    p.add_argument('--summary-only', action='store_true')
    p.add_argument('--inventory', type=Path, help='Check named decoded hashes against frontend_flow_inventory output')
    p.add_argument('--verify-dol', type=Path, help='Execute original To offset fragment (optional Unicorn dependency)')
    a = p.parse_args()
    oracle = verify_original_offsets(a.verify_dol) if a.verify_dol else None
    if a.input.is_dir():
        a.output.mkdir(parents=True, exist_ok=True)
        results, errors = [], []
        for path in sorted(a.input.glob('*.fng')):
            try:
                package = parse_package(path.read_bytes())
                result = summary(package)
                result['input_file'] = path.name
                results.append(result)
                if not a.summary_only:
                    (a.output/(path.name+'.json')).write_text(json.dumps(package, indent=2, allow_nan=False)+'\n')
            except (FngError, OSError) as exc:
                errors.append({'file': path.name, 'error': str(exc)})
        by_hash = {r['source_sha256']: r for r in results}
        numeric = ('resources', 'objects', 'root_objects', 'scripts', 'tracks', 'keys', 'events')
        inventory_check = None
        if a.inventory:
            inventory = json.loads(a.inventory.read_text())
            by_file = {r['input_file']: r for r in results}
            expected = inventory['packages']
            failures = [r['name'] for r in expected if r['name'] not in by_file or
                        by_file[r['name']]['source_sha256'] != r['decoded_sha256']]
            inventory_check = {'expected_packages': len(expected), 'mismatches': failures,
                               'source_sha256': inventory['source_sha256']}
            if failures:
                errors.append({'inventory_mismatches': failures})
        report = {'schema': 1, 'packages': results, 'unique_source_packages': len(by_hash),
                  'unique_totals': {n: sum(r[n] for r in by_hash.values()) for n in numeric},
                  'inventory_check': inventory_check, 'original_offset_verification': oracle,
                  'errors': errors}
        (a.output/'summary.json').write_text(json.dumps(report, indent=2)+'\n')
        print(json.dumps({'input_files': len(results), 'unique_source_packages': len(by_hash),
                          'unique_totals': report['unique_totals'], 'errors': errors}))
        return bool(errors)
    package = parse_package(a.input.read_bytes())
    a.output.parent.mkdir(parents=True, exist_ok=True)
    a.output.write_text(json.dumps(summary(package) if a.summary_only else package, indent=2, allow_nan=False)+'\n')
    print(json.dumps(summary(package)))
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
