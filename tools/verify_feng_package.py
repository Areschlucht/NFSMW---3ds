#!/usr/bin/env python3
"""Compare native bounded FNG views with original-file Python extraction.

Original FNGs are caller-supplied private inputs, never included in source Git.
Also executes the standalone C malformed-input harness under ASan/UBSan.
"""
import argparse
import ctypes as C
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import tempfile
from frontend_fng_layout import parse_package


class Span(C.Structure):
    _fields_ = [('data', C.c_void_p), ('bytes', C.c_size_t)]


class Package(C.Structure):
    _fields_ = [(name, Span) for name in ('source', 'types', 'names', 'requests', 'objects')] + [
        ('name', C.c_char_p), ('filename', C.c_char_p)] + [(name, C.c_uint32) for name in
        ('flags', 'resource_count', 'object_count', 'root_count', 'button_count', 'opaque_root_chunks')]


class Resource(C.Structure):
    _fields_ = [(name, C.c_uint32) for name in ('id', 'type', 'flags', 'handle', 'user_param')] + [('filename', C.c_char_p)]


class Object(C.Structure):
    _fields_ = [(name, Span) for name in ('chunk', 'tags', 'static_data')] + [(name, C.c_uint32) for name in
        ('type', 'guid', 'parent_guid', 'name_hash', 'flags', 'resource_index', 'script_count')] + [('has_parent', C.c_bool)]


class Script(C.Structure):
    _fields_ = [('tags', Span)] + [(name, C.c_uint32) for name in ('id', 'flags', 'track_count', 'chain_to_id')] + [
        ('length_time_units', C.c_int32), ('object_data_bytes', C.c_size_t), ('has_chain', C.c_bool)]


class Track(C.Structure):
    _fields_ = [('keys', Span), ('offset_bytes', C.c_uint32), ('key_count', C.c_uint32), ('length_time_units', C.c_int32)] + [
        (name, C.c_uint8) for name in ('parameter_type', 'parameter_size', 'interpolation', 'action')]


def configure(lib):
    declarations = {
        'package_open': [C.POINTER(Package), C.c_void_p, C.c_size_t],
        'resource': [C.POINTER(Package), C.c_uint32, C.POINTER(Resource)],
        'object': [C.POINTER(Package), C.c_uint32, C.POINTER(Object)],
        'object_script': [C.POINTER(Object), C.c_uint32, C.POINTER(Script)],
        'script_track': [C.POINTER(Script), C.c_uint32, C.POINTER(Track)],
        'track_key': [C.POINTER(Track), C.c_uint32, C.POINTER(C.c_int32), C.POINTER(C.c_uint32)],
        'object_tag': [C.POINTER(Object), C.c_char_p, C.POINTER(Span)],
    }
    for name, args in declarations.items():
        f = getattr(lib, 'mw_feng_'+name)
        f.argtypes, f.restype = args, C.c_bool


def verify(directory, sanitize):
    root = Path(__file__).resolve().parents[1]
    sources = [str(root/'source_bmw/mw_feng_package.c')]
    counts = dict(packages=0, resources=0, objects=0, scripts=0, tracks=0, keys=0)
    hashes = set()
    paths = []
    with tempfile.TemporaryDirectory(prefix='mw-native-feng-') as tmp:
        library = Path(tmp)/'package.so'
        base = ['cc', '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-pedantic', '-I'+str(root/'include')]
        subprocess.run(base+['-fPIC', '-shared', *sources, '-o', str(library)], check=True)
        lib = C.CDLL(str(library)); configure(lib)
        for path in sorted(directory.glob('*.fng')):
            data = path.read_bytes(); digest = hashlib.sha256(data).hexdigest()
            if digest in hashes:
                continue
            hashes.add(digest); paths.append(path)
            expected = parse_package(data)
            raw, package = C.create_string_buffer(data), Package()
            assert lib.mw_feng_package_open(C.byref(package), raw, len(data)), path
            assert package.name.decode() == expected['name']
            assert package.filename.decode() == expected['filename']
            assert package.flags == expected['flags']
            assert package.resource_count == len(expected['resources'])
            assert package.object_count == len(expected['objects'])
            assert package.root_count == expected['declared_object_count']
            assert package.button_count == expected['button_count']
            assert package.opaque_root_chunks == len(expected['deferred_chunks'])
            for i, row in enumerate(expected['resources']):
                resource = Resource()
                assert lib.mw_feng_resource(C.byref(package), i, C.byref(resource))
                for name in ('id', 'type', 'flags', 'handle', 'user_param'):
                    assert getattr(resource, name) == row[name], (path, i, name)
                assert resource.filename.decode() == row['filename']
                counts['resources'] += 1
            for i, row in enumerate(expected['objects']):
                obj = Object()
                assert lib.mw_feng_object(C.byref(package), i, C.byref(obj))
                for name in ('type', 'guid', 'name_hash', 'flags', 'resource_index'):
                    assert getattr(obj, name) == row[name], (path, i, name)
                assert obj.has_parent == (row['parent_guid'] is not None)
                if obj.has_parent:
                    assert obj.parent_guid == row['parent_guid']
                assert C.string_at(obj.static_data.data, obj.static_data.bytes).hex() == row['static']['raw_hex']
                assert obj.script_count == len(row['scripts'])
                for j, script_row in enumerate(row['scripts']):
                    script = Script()
                    assert lib.mw_feng_object_script(C.byref(obj), j, C.byref(script))
                    for name in ('id', 'flags', 'length_time_units'):
                        assert getattr(script, name) == script_row[name]
                    assert script.has_chain == ('chain_to_id' in script_row)
                    if script.has_chain:
                        assert script.chain_to_id == script_row['chain_to_id']
                    assert script.track_count == len(script_row['tracks'])
                    for k, track_row in enumerate(script_row['tracks']):
                        track = Track()
                        assert lib.mw_feng_script_track(C.byref(script), k, C.byref(track))
                        for name in ('parameter_type', 'parameter_size', 'interpolation', 'action', 'length_time_units', 'offset_bytes'):
                            assert getattr(track, name) == track_row[name], (path, i, j, k, name)
                        assert track.key_count == len(track_row['keys'])
                        for n, key in enumerate(track_row['keys']):
                            stamp, words = C.c_int32(), (C.c_uint32*4)()
                            assert lib.mw_feng_track_key(C.byref(track), n, C.byref(stamp), words)
                            assert stamp.value == key['time_units']
                            assert struct.pack('<4I', *words)[:track.parameter_size].hex() == key['raw_hex']
                            counts['keys'] += 1
                        counts['tracks'] += 1
                    counts['scripts'] += 1
                counts['objects'] += 1
            counts['packages'] += 1
        if not paths:
            raise ValueError('No original FNG input files')
        harness = Path(tmp)/'malformed'
        flags = ['-fsanitize=address,undefined', '-fno-omit-frame-pointer', '-no-pie'] if sanitize else []
        subprocess.run(base+flags+[*sources, str(root/'tests/test_feng_package.c'), '-o', str(harness)], check=True)
        subprocess.run([str(harness), *map(str, paths)], check=True)
    return {'schema': 1, 'compared': counts, 'unique_source_sha256': sorted(hashes),
            'asan_ubsan': sanitize, 'scope': 'Bounded source views and raw keys, not script/event execution or rendered menus'}


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('directory', type=Path)
    p.add_argument('--output', type=Path)
    p.add_argument('--sanitize', action='store_true')
    a = p.parse_args(); result = verify(a.directory, a.sanitize)
    if a.output:
        a.output.parent.mkdir(parents=True, exist_ok=True)
        a.output.write_text(json.dumps(result, indent=2)+'\n')
    print(json.dumps({k: v for k, v in result.items() if k != 'unique_source_sha256'}))


if __name__ == '__main__':
    main()
