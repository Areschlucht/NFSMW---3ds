#!/usr/bin/env python3
"""Read bounded original MC_List picker data; write private research JSON.

No renderer, filesystem aliases, game state, or original asset is modified.
The report includes authored source data and must remain outside source Git.
"""
import argparse
from collections import Counter
import hashlib
import json
from pathlib import Path

from frontend_fng_layout import parse_package
from frontend_menu_controller_reference import DOL_SHA
from material_recovery_vehicle import texture_hash
from vehicle_dol import DolImage
from verify_feng_messages import response_records

PACKAGE_SHA = 'aed6e3d8c88fef1c63b794b3c6434a8791e75205a2060581844815fbeb961b45'


def responses(owner, label):
    chunks = [c for c in owner['deferred_chunks'] if c['name'] == label]
    if len(chunks) > 1:
        raise ValueError('Duplicate response table')
    return response_records(bytes.fromhex(chunks[0]['payload_hex'])) if chunks else []


def extract(package_path, dol_path):
    raw, executable = package_path.read_bytes(), dol_path.read_bytes()
    if hashlib.sha256(raw).hexdigest() != PACKAGE_SHA:
        raise ValueError('MC_List USA source identity differs')
    if hashlib.sha256(executable).hexdigest() != DOL_SHA:
        raise ValueError('USA executable identity differs')
    package, dol = parse_package(raw), DolImage(executable)
    objects = {o['name_hash']: o for o in package['objects']}
    # These binary instructions distinguish original behavior from two
    # incorrect recovered C++ expressions: one-shot population and DoSelect.
    binary = {0x8013e808: 0x2c000000, 0x8013e80c: 0x408201e0,
              0x8013e810: 0x38000001, 0x8013e818: 0x901c00f4,
              0x8013e9b4: 0x807c004c, 0x8013e9c4: 0x83cb0190,
              0x8013e9d8: 0x801d003c, 0x8013e9e8: 0x4e800021}
    if any(dol.u32(address) != word for address, word in binary.items()):
        raise ValueError('Original controller instruction proof differs')
    assert dol.c_string(0x803e1e28) == 'MC_List.fng'
    for address, text in [(0x803e1f9c, 'option_name_%d'),
                          (0x803e1fac, 'option_data_%d'),
                          (0x803e1fbc, 'option_mouse_%d')]:
        assert dol.c_string(address) == text
    assert Counter(o['type'] for o in package['objects']) == {1: 36, 2: 15, 5: 18}
    rows = []
    marker = objects[0x06745352]
    marker_responses = responses(marker, 'MsgR')
    for index in range(1, 9):
        hashes = {kind: texture_hash(('option_%s_%d' % (kind, index)).upper())
                  for kind in ('name', 'data', 'mouse')}
        name, backing = objects[hashes['name']], objects[hashes['mouse']]
        assert name['type'] == 2 and backing['type'] == 1
        assert hashes['data'] not in objects
        highlight = next(s for s in name['scripts'] if s['id'] == 0x249db7b7)
        event = 0x1b20c2 + index - 1
        assert highlight['events'] == [{'event_id': event, 'target': 0xfffffffc, 'time_units': 0}]
        assert next(r for r in marker_responses if r['message'] == event)['commands'] == [
            {'id': 0, 'parameter': event, 'target': 0, 'string': None}]
        rows.append({'slot': index, 'hashes': hashes, 'name_object': name,
                     'backing_object': backing, 'data_object': None})
    assert 0x47ff4e7c not in objects and 0x48d4fcae not in objects
    handler = objects[0xcd0dec7f]
    call = next(s for s in handler['scripts'] if s['id'] == 0x13c37b)
    assert call['length_time_units'] == 300
    assert call['events'] == [
        {'event_id': 0x8cb81f09, 'target': 0, 'time_units': 300},
        {'event_id': 0x35f8620b, 'target': 0xffffffff, 'time_units': 300}]
    scrollbar = {}
    for suffix in ('Backing', 'Handle', 'Arrow_1', 'Arrow_2', 'Backing_End_1', 'Backing_End_2'):
        key = texture_hash(('Scrollbar_'+suffix).upper())
        scrollbar[suffix] = {'hash': key, 'object': objects.get(key)}
    assert scrollbar['Backing']['object']['static']['size'][:2] == [8.0, 140.0]
    assert scrollbar['Backing']['object']['static']['position'][1] == -15.0
    assert scrollbar['Backing_End_1']['object'] is None
    assert scrollbar['Backing_End_2']['object'] is None
    return {'schema': 1, 'source_sha256': PACKAGE_SHA, 'executable_sha256': DOL_SHA,
            'time_units_per_second': 1200, 'package': package,
            'package_responses': responses(package, 'PkgR'), 'rows': rows,
            'event_handler': handler, 'event_handler_responses': responses(handler, 'MsgR'),
            'row_marker': marker, 'row_marker_responses': marker_responses,
            'scrollbar': scrollbar,
            'binary_instruction_proof': {f'{a:08x}': f'{w:08x}' for a, w in binary.items()},
            'bounds': {'slots': 8, 'object_types': [1, 2, 5], 'cloning_needed': False},
            'limits': ['Controller behavior is researched, not a native picker implementation.',
                       'Storage errors, confirmation flows and SD adaptation are not emulated.',
                       'Static positions alone do not describe the rendered screen.']}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--package', required=True, type=Path)
    parser.add_argument('--dol', required=True, type=Path)
    parser.add_argument('--output', required=True, type=Path)
    args = parser.parse_args()
    if args.output.resolve().is_relative_to(Path(__file__).resolve().parents[1]):
        raise ValueError('Original-data report must stay outside the source repository')
    report = extract(args.package, args.dol)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(report, indent=2)+'\n')
    print('Verified original MC_List: 8 fixed slots, 69 objects, types 1/2/5; private report written')


if __name__ == '__main__':
    main()
