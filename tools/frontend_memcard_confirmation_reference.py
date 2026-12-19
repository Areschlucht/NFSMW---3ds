#!/usr/bin/env python3
"""Extract original GC memory-card locale and confirmation evidence privately."""
import argparse
import hashlib
import json
from pathlib import Path
import struct

from frontend_fng_layout import parse_package
from frontend_menu_controller_reference import DOL_SHA
from frontend_memcard_list_reference import responses
from vehicle_dol import DolImage

LOCALE_SHA = '7d6011941609a0f2c77ba2be53ed0af3a6cfb1a02306628dccafdb21461b8df8'
PACKAGE_SHA = 'bffaebe50ab092acada69f8c28afcd4bd1bc951630157f90746460c44f1b60ba'


def locale_entries(raw):
    """Decode the supplied LOCH/LOCI/LOCL without mutating UTF-16 endian order."""
    if hashlib.sha256(raw).hexdigest() != LOCALE_SHA:
        raise ValueError('Original English memory-card locale identity differs')
    sections, cursor = {}, 0
    while cursor < len(raw):
        if cursor + 8 > len(raw):
            raise ValueError('Partial locale chunk header')
        name, size = struct.unpack_from('<4sI', raw, cursor)
        if name in sections or size < 8 or size > len(raw)-cursor:
            raise ValueError('Invalid/duplicate locale chunk extent')
        sections[name] = (cursor, size)
        cursor += size
    if set(sections) != {b'LOCH', b'LOCI', b'LOCL'}:
        raise ValueError('Unexpected original locale chunk set')
    ident, count = sections[b'LOCI'][0], struct.unpack_from('<I', raw, sections[b'LOCI'][0]+8)[0]
    text, text_size = sections[b'LOCL']
    text_count = struct.unpack_from('<I', raw, text+12)[0]
    if count != 40 or text_count != 40 or sections[b'LOCI'][1] != 16+count*4:
        raise ValueError('Unexpected original locale index counts')
    result = {}
    for i in range(count):
        key, index = struct.unpack_from('<HH', raw, ident+16+i*4)
        if key in result or index >= text_count:
            raise ValueError('Duplicate locale ID or out-of-range row')
        offset = struct.unpack_from('<I', raw, text+16+index*4)[0]
        if offset < 16+text_count*4 or offset % 2 or offset >= text_size:
            raise ValueError('Invalid locale string offset')
        start, end = text+offset, text+offset
        while end+2 <= text+text_size and raw[end:end+2] != b'\0\0':
            end += 2
        if end+2 > text+text_size:
            raise ValueError('Unterminated UTF-16 locale string')
        result[key] = {'row': index, 'file_offset': start,
                       'text': raw[start:end].decode('utf-16-le')}
    return result


def extract(package_path, locale_path, dol_path):
    data, executable = package_path.read_bytes(), dol_path.read_bytes()
    if hashlib.sha256(data).hexdigest() != PACKAGE_SHA or hashlib.sha256(executable).hexdigest() != DOL_SHA:
        raise ValueError('Original MC_Main_GC or USA DOL identity differs')
    package, dol = parse_package(data), DolImage(executable)
    locale = locale_entries(locale_path.read_bytes())
    proof = {0x80397124: 0x38600025, 0x80397138: 0x38800905,
             0x8038d004: 0x57e0063e, 0x8038d030: 0x7fff4671,
             0x80188150: 0x809e0004, 0x80188154: 0x7f43d378,
             0x80188208: 0x7fa3eb78, 0x8018820c: 0x480020e5}
    if any(dol.u32(a) != word for a, word in proof.items()):
        raise ValueError('Original warning/response instruction proof differs')
    objects = {o['name_hash']: o for o in package['objects']}
    buttons = []
    for i in range(3):
        obj = objects[0xb8a7c6cc+i]
        script = next(s for s in obj['scripts'] if s['id'] == 0xae59d884)
        assert script['length_time_units'] == 300
        assert script['events'] == [
            {'event_id': 0xc502df5d, 'target': 0xffffffff, 'time_units': 0},
            {'event_id': 0x58b123f7, 'target': 0xfffffffc, 'time_units': 200},
            {'event_id': 0x0c407210, 'target': 0xffffffff, 'time_units': 300}]
        buttons.append({'object': obj, 'responses': responses(obj, 'MsgR')})
    return {'schema': 1, 'source_sha256': PACKAGE_SHA, 'locale_sha256': LOCALE_SHA,
            'executable_sha256': DOL_SHA, 'time_units_per_second': 1200,
            'locale_entries': locale, 'delete_warning': locale[37],
            'choice_locale_ids_in_order': [5, 9], 'default_choice_index': 0,
            'buttons': buttons, 'message_object': objects[0x1e2640fa],
            'package': package, 'package_responses': responses(package, 'PkgR'),
            'binary_instruction_proof': {f'{a:08x}': f'{w:08x}' for a, w in proof.items()},
            'limits': ['Native storage and the original library task state machine are not implemented.',
                       'The warning has no alias-name format parameter.',
                       'Do not replace supplied locale choices with generic frontend Yes/No strings.']}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('package', 'locale', 'dol', 'output'):
        parser.add_argument('--'+name, required=True, type=Path)
    args = parser.parse_args()
    if args.output.resolve().is_relative_to(Path(__file__).resolve().parents[1]):
        raise ValueError('Original-data report must remain outside source Git')
    report = extract(args.package, args.locale, args.dol)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(report, indent=2)+'\n')
    print('Verified original GC confirmation: 40 locale entries, 3 button event tracks, original choices 5/9')


if __name__ == '__main__':
    main()
