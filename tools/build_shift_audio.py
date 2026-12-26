"""USA EAXCar ShiftSND bindings and AEMS down/up selections."""
import hashlib
import json
import struct
from pathlib import Path
from audit_whole_game import ATTR_SHA
from build_game_audio import encode
from game_audio_event_reference import observed, sample_map
from vehicle_attributes import VehicleAttributes
from vehicle_vlt_hash import vlt_hash


def build(attributes, dol, audio, output):
    raw = attributes.read_bytes()
    if hashlib.sha256(raw).hexdigest() != ATTR_SHA:
        raise ValueError('Unexpected vehicle database')
    db = VehicleAttributes(raw)
    exe = dol.read_bytes()
    banks = {}
    manifest = json.loads((audio/'decoded-manifest.json').read_text())
    for entry in manifest['banks']:
        src = entry['source']
        name = src['candidate_name'].replace(chr(92), '/')
        if not name.startswith('SOUND/Shifting/'):
            continue
        key = src['hash']
        bank = (audio/src['file']).read_bytes()
        banks[name.split('/')[-1]] = int(key, 16)
        for selector in (0, 1):
            result = observed(exe, bank, selector, 20000, expected_sha=src['sha256'])
            index = sample_map(bank, expected_count=len(entry['streams']))[result['bank_sample']]
            stream, = [s for s in entry['streams'] if s['index'] == index]
            wav = audio/'decoded'/f'{key}_{index:03d}.wav'
            if hashlib.sha256(wav.read_bytes()).hexdigest() != stream['sha256']:
                raise ValueError('Unexpected shift PCM')
            encode(wav, output/f'{key}_{selector}.nag', src['sha256'])

    def value(row, field):
        return db.field_value(row, field)['value']

    count = 0
    for (kind, key), row in db.collections.items():
        if kind != vlt_hash('pvehicle'):
            continue
        try:
            refs = value(row, 'ShiftSND')['values']
        except KeyError:
            continue
        if not refs:
            continue
        patterns = []
        for ref in refs:
            cls, pattern, _, level = struct.unpack('>IIIB3x', bytes.fromhex(ref['raw_hex']))
            if cls != vlt_hash('shiftpattern'):
                raise ValueError('Unexpected ShiftSND reference')
            item = db.collections[cls, pattern]
            patterns.append((level, banks[value(item, 'BankName')['text']],
                             value(item, 'Down_Vol_Shift'), value(item, 'Up_Vol_Shift')))
        records = bytearray(b'NSH1'+struct.pack('<I', key))
        for installed in range(5):
            current = 4 - value(row, 'transmission_upgrades') + installed
            selected = patterns[0]
            for pattern in patterns:
                if pattern[0] > current:
                    break
                selected = pattern
            records.extend(struct.pack('<IHH', *selected[1:]))
        (output/f'{key:08x}.nsh').write_bytes(records)
        count += 1
    print(count, 'shift profiles,', len(banks), 'original banks')
