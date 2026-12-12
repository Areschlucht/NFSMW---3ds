#!/usr/bin/env python3
"""Boundaries that must fail before original FEng pointers become usable."""
import math
from pathlib import Path
import struct
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]/'tools'))
from frontend_fng_layout import FngError, INIT, parse_package, parse_script


def chunk(name, payload, nested=False):
    ident = int.from_bytes(name.encode('ascii'), 'little') | (0x80000000 if nested else 0)
    return struct.pack('<II', ident, len(payload))+payload


def tag(name, payload):
    return name.encode('ascii')+struct.pack('<H', len(payload))+payload


def uint(value):
    return struct.pack('<I', value)


def script(field_offset=28, parameter_size=12, kind=4, key_payload=None):
    if key_payload is None:
        key_payload = struct.pack('<i3f', 0, 10.0, -20.0, 3.0)
    return chunk('Scrp', tag('Sh', struct.pack('<IiIi', INIT, 320, 0, 1))+
                 tag('FI', struct.pack('<4BI', kind, parameter_size, 1, 0, 320))+
                 tag('To', struct.pack('<I', field_offset//4))+
                 tag('Kd', key_payload))


def obj(guid=1, parent=None, kind=5, resource=0, scripts=None, static=None):
    if static is None:
        static = struct.pack('<4i13f', 1, 2, 3, 255, 0, 0, 0, 1, 2, 3, 0, 0, 0, 1, 1, 1, 1)
    properties = tag('Ot', uint(kind))+tag('Oh', uint(123))
    properties += tag('OP', struct.pack('<4I', guid, 123, 0x40000000, resource))
    if parent is not None:
        properties += tag('PA', uint(parent))
    properties += tag('SA', static)
    return chunk('FObj', chunk('ObjD', properties)+(script() if scripts is None else scripts), True)


def package(objects=None, requests=None, resource_count=1, root_count=1, extra=b''):
    objects = obj() if objects is None else objects
    requests = struct.pack('<6I', 0x1234, 0, 1, 0, 0, 0) if requests is None else requests
    name, filename = b'Test.fng\0', b'Global\\Test.fng\0'
    header = struct.pack('<6I', 0x20000, 0, resource_count, root_count, len(name), len(filename))+name+filename
    resources = chunk('ResL', chunk('RsNm', b'original.tga\0')+
                      chunk('RsRq', uint(len(requests)//24)+requests), True)
    types = struct.pack('<4I', 5, 68, 2, 68)
    return chunk('FEng', chunk('PkHd', header)+chunk('TypS', types)+resources+
                 chunk('ObjL', chunk('Butn', uint(0))+objects, True)+extra, True)


class PackageTests(unittest.TestCase):
    def test_authored_position_color_order_and_keys(self):
        result = parse_package(package())
        self.assertEqual(result['resources'][0]['filename'], 'original.tga')
        group = result['objects'][0]
        self.assertEqual(group['static']['color_bgra'], [1, 2, 3, 255])
        self.assertEqual(group['static']['position'], [1, 2, 3])
        track = group['scripts'][0]['tracks'][0]
        self.assertTrue(group['scripts'][0]['is_init'])
        self.assertEqual(track['field'], 'position')
        self.assertEqual(track['offset_bytes'], 28)
        self.assertEqual(track['keys'][0]['value'], [10, -20, 3])
        # SA is exported separately; keys must not be silently applied as if
        # there were no startup scripts or hierarchy/world transforms.
        self.assertEqual(group['static']['position'], [1, 2, 3])

    def test_nested_group_hierarchy(self):
        result = parse_package(package(objects=obj()+obj(guid=2, parent=1)))
        self.assertEqual(result['objects'][1]['parent_guid'], 1)

    def test_parent_must_be_existing_group(self):
        for objects in (obj(parent=2)+obj(guid=2),
                        obj(kind=2)+obj(guid=2, parent=1),
                        obj(parent=1)):
            with self.subTest(objects=len(objects)), self.assertRaises(FngError):
                parse_package(package(objects=objects))

    def test_duplicate_guid_rejected(self):
        with self.assertRaisesRegex(FngError, 'duplicate object GUID'):
            parse_package(package(objects=obj()+obj(), root_count=2))

    def test_resource_pointer_is_bounded(self):
        with self.assertRaisesRegex(FngError, 'string offset'):
            parse_package(package(requests=struct.pack('<6I', 1, 99, 1, 0, 0, 0)))
        with self.assertRaisesRegex(FngError, 'resource index'):
            parse_package(package(objects=obj(resource=1)))

    def test_header_counts_checked_as_roots_not_all_objects(self):
        with self.assertRaisesRegex(FngError, 'root-object count'):
            parse_package(package(objects=obj()+obj(guid=2, parent=1), root_count=2))
        with self.assertRaisesRegex(FngError, 'resource/root-object count'):
            parse_package(package(resource_count=2))

    def test_every_truncation_rejected(self):
        data = package()
        for length in range(len(data)):
            with self.subTest(length=length), self.assertRaises(FngError):
                parse_package(data[:length])

    def test_child_cannot_escape_parent_even_when_file_has_bytes(self):
        data = bytearray(package())
        struct.pack_into('<I', data, 12, len(data))  # PkHd overlaps its siblings.
        with self.assertRaisesRegex(FngError, 'escapes parent'):
            parse_package(bytes(data))

    def test_tag_cannot_escape_chunk(self):
        broken = chunk('ObjD', b'Ot'+struct.pack('<H', 0xffff)+b'\0'*4)
        with self.assertRaisesRegex(FngError, 'tag escapes'):
            parse_package(package(objects=chunk('FObj', broken, True)))

    def test_field_cannot_write_past_object_state(self):
        with self.assertRaisesRegex(FngError, 'escapes object data'):
            parse_package(package(objects=obj(scripts=script(field_offset=64))))

    def test_empty_and_partial_key_records_rejected(self):
        for raw in (b'', b'\0'*15, b'\0'*17):
            with self.subTest(raw=len(raw)), self.assertRaisesRegex(FngError, 'partial key'):
                parse_package(package(objects=obj(scripts=script(key_payload=raw))))

    def test_key_parameter_size_cannot_exceed_generic_value(self):
        with self.assertRaisesRegex(FngError, 'parameter size'):
            parse_package(package(objects=obj(scripts=script(parameter_size=20))))

    def test_nonfinite_values_rejected(self):
        for value in (math.inf, -math.inf, math.nan):
            with self.subTest(value=value), self.assertRaisesRegex(FngError, 'nonfinite'):
                parse_package(package(objects=obj(scripts=script(key_payload=struct.pack('<i3f', 0, value, 0, 0)))))

    def test_unknown_chunks_remain_explicit(self):
        result = parse_package(package(extra=chunk('XXXX', b'original')))
        self.assertEqual(result['deferred_chunks'][0]['name'], 'XXXX')
        self.assertEqual(result['deferred_chunks'][0]['payload_hex'], b'original'.hex())

    def test_track_count_mismatch_rejected(self):
        raw = bytearray(script())
        # Sh begins at 8, its payload at 12, count is its fourth word.
        struct.pack_into('<I', raw, 24, 2)
        with self.assertRaisesRegex(FngError, 'track count'):
            parse_package(package(objects=obj(scripts=bytes(raw))))


if __name__ == '__main__':
    unittest.main()
