#!/usr/bin/env python3
"""Original pixel preservation and malformed native resource boundaries."""
from pathlib import Path
import struct
import sys
import tempfile
import unittest
import zlib

sys.path.insert(0, str(Path(__file__).resolve().parents[1]/'tools'))
from build_feng_resources import (build, inspect_resource, inverse_tiled_rgba8,
                                 make_resource, resource_key, resolve_request,
                                 write_identical)


def texture(width=8, height=8):
    rgba = bytes(component for y in range(height) for x in range(width)
                 for component in ((x*37+y*5+23)&255, (x*11+y*71+45)&255,
                                   (x*19+y*23+67)&255, (x*29+y*31)&255))
    return {'width': width, 'height': height, 'rgba': rgba, 'hash': '0cd55e13',
            'alpha_test_mode': 2, 'blend_mode': 7, 'source': 'GLOBALA'}


def request(name='MW_Logo.tga', kind=1):
    return {'index': 3, 'id': 0x54b3cbaf, 'filename': name, 'type': kind,
            'flags': 0, 'handle': 0, 'user_param': 0}


def corrected_crc(data):
    struct.pack_into('<I', data, 12, zlib.crc32(data[16:]))
    return bytes(data)


class ResourceTests(unittest.TestCase):
    def test_roundtrip_every_pixel_in_rectangular_tiles(self):
        for width, height in ((8, 8), (8, 16), (16, 8), (64, 32)):
            original = texture(width, height)
            with self.subTest(width=width, height=height):
                result = inspect_resource(make_resource(original, '12'*32))
                self.assertEqual(result['rgba'], original['rgba'])
                self.assertEqual((result['width'], result['height']), (width, height))
                self.assertEqual(result['source_archive_sha256'], '12'*32)
                self.assertEqual((result['alpha_test_mode'], result['blend_mode']), (2, 7))

    def test_known_morton_order_and_abgr_channel_order(self):
        original = texture(16, 8)
        data = make_resource(original, '12'*32)[128:]
        # Independently enumerated first Morton texels and next tile boundary.
        for slot, x, y in ((0, 0, 0), (1, 1, 0), (2, 0, 1), (3, 1, 1),
                           (4, 2, 0), (8, 0, 2), (63, 7, 7), (64, 8, 0)):
            original_pixel = original['rgba'][(y*16+x)*4:(y*16+x+1)*4]
            self.assertEqual(data[slot*4:slot*4+4], original_pixel[::-1])

    def test_zero_alpha_keeps_original_nonzero_rgb(self):
        original = texture()
        self.assertEqual(original['rgba'][:4], bytes((23, 45, 67, 0)))
        data = make_resource(original, '12'*32)
        self.assertEqual(data[128:132], bytes((0, 67, 45, 23)))
        self.assertEqual(inspect_resource(data)['rgba'][:4], original['rgba'][:4])

    def test_every_truncation_and_trailing_data_rejected(self):
        data = make_resource(texture(), '12'*32)
        for length in range(len(data)):
            with self.subTest(length=length), self.assertRaises(ValueError):
                inspect_resource(data[:length])
        with self.assertRaises(ValueError):
            inspect_resource(data+b'\0')

    def test_bad_header_fields_rejected_even_with_recomputed_crc(self):
        valid = make_resource(texture(), '12'*32)
        for offset, value in ((4, 2), (8, len(valid)+4), (16, 3), (20, 7),
                              (24, 0), (28, 2), (32, 127), (36, 255),
                              (40, 256), (44, 256), (112, 1)):
            damaged = bytearray(valid)
            struct.pack_into('<I', damaged, offset, value)
            # A different valid key is allowed, so offset16 must be excluded
            # from invalid fields: its binding is established by the manifest.
            if offset == 16:
                self.assertEqual(inspect_resource(corrected_crc(damaged))['texture_hash'], '00000003')
                continue
            with self.subTest(offset=offset), self.assertRaises(ValueError):
                inspect_resource(corrected_crc(damaged))

    def test_payload_crc_and_decoded_pixel_digest_independently_checked(self):
        damaged = bytearray(make_resource(texture(), '12'*32))
        damaged[-1] ^= 1
        with self.assertRaisesRegex(ValueError, 'CRC'):
            inspect_resource(bytes(damaged))
        with self.assertRaisesRegex(ValueError, 'RGBA digest'):
            inspect_resource(corrected_crc(damaged))

    def test_original_dimensions_are_never_resized(self):
        for width, height in ((4, 8), (12, 8), (8, 2048), (0, 8)):
            with self.subTest(width=width, height=height), self.assertRaises(ValueError):
                make_resource(texture(width, height), '12'*32)
        malformed = texture()
        malformed['rgba'] = malformed['rgba'][:-1]
        with self.assertRaises(ValueError):
            make_resource(malformed, '12'*32)

    def test_inverse_does_not_read_partial_payload(self):
        with self.assertRaises(ValueError):
            inverse_tiled_rgba8(b'\0'*255, 8, 8)

    def test_resource_key_uses_full_uppercase_basename_not_request_id(self):
        for name in ('MW_Logo.tga', 'mw_logo.TGA', 'Global\\MW_Logo.tga', '/menu/MW_Logo.tga'):
            self.assertEqual(resource_key(name), 0x0cd55e13)
        self.assertEqual(resource_key('MAIN_ICON_PROFILE_MANAGER.tga'), 0x6b303856)
        self.assertNotEqual(resource_key('MAIN_ICON_PROFILE_MANAGER.tga'),
                            resource_key('MAIN_ICON_PROFILE_MANAG.tga'))
        resolved = resolve_request(request(), {0x0cd55e13: [texture()]})
        self.assertEqual(resolved['id'], 0x54b3cbaf)
        self.assertEqual(resolved['index'], 3)
        self.assertEqual(resolved['texture_hash'], '0cd55e13')
        self.assertEqual(resolved['file'], 'resources/0cd55e13.nfr')

    def test_font_atlas_is_explicitly_not_font_metrics(self):
        result = resolve_request(request(kind=2), {0x0cd55e13: [texture()]})
        self.assertEqual(result['status'], 'converted')
        self.assertIn('not_converted', result['font_metrics'])

    def test_dynamic_other_and_missing_resources_remain_unresolved(self):
        for original, reason in ((request('(Multi-Textured Image)', 7), 'dynamic_multi_texture_resource'),
                                 (request('ealogo.avi', 4), 'resource_type_not_image_or_font_atlas'),
                                 (request('PC_key_1.tga'), 'texture_absent_from_supplied_source_set')):
            result = resolve_request(original, {})
            self.assertEqual(result['status'], 'unresolved')
            self.assertEqual(result['reason'], reason)
            self.assertNotIn('file', result)

    def test_conflicting_original_textures_are_not_arbitrarily_selected(self):
        first, second = texture(), texture()
        second['rgba'] = b'\0'*256
        second['source'] = 'FRONTB'
        result = resolve_request(request(), {0x0cd55e13: [first, second]})
        self.assertEqual(result['status'], 'unresolved')
        self.assertEqual(result['reason'], 'conflicting_original_texture_candidates')
        self.assertNotIn('file', result)

    def test_equivalent_original_candidates_may_share_pixels(self):
        first, second = texture(), texture()
        second['source'] = 'FRONTB'
        result = resolve_request(request(), {0x0cd55e13: [first, second]})
        self.assertEqual(result['status'], 'converted')
        self.assertEqual(result['source_candidates'], ['GLOBALA', 'FRONTB'])

    def test_wrong_archive_identity_cannot_write_output(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            bad = root/'not-original.bun'
            bad.write_bytes(b'wrong input')
            destination = root/'output'
            with self.assertRaisesRegex(ValueError, 'archive identity'):
                build([], {'GLOBALA': bad}, destination)
            self.assertFalse(destination.exists())

    def test_existing_different_file_is_preserved(self):
        with tempfile.TemporaryDirectory() as temporary:
            target = Path(temporary)/'resource.nfr'
            target.write_bytes(b'preserve')
            write_identical(target, b'preserve')
            with self.assertRaisesRegex(ValueError, 'Refusing to overwrite'):
                write_identical(target, b'replace')
            self.assertEqual(target.read_bytes(), b'preserve')


if __name__ == '__main__':
    unittest.main()
