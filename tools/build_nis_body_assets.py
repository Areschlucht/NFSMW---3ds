#!/usr/bin/env python3
"""Export source NIS bodies without requiring a human racer powertrain.

Traffic legitimately has no induction/NOS components. Its source body, chassis,
tires and ground-placement data are exported directly rather than filling those
missing components with another car's engine.
"""
import argparse
import hashlib
import json
from pathlib import Path
import re
import struct
import zlib

from build_vehicle_body_spec import export as spec_export
from build_vehicle_dynamics import export as dynamics_export
from build_vehicle_source import export as owner_export
from vehicle_attributes import VehicleAttributes
from vehicle_ppc_reference import DOL_SHA256
from vehicle_verify_original import ATTR_SHA
from vehicle_vlt_hash import vlt_hash
from world_collision_response_shapes import body_packages

BANK_SHA = 'da02353de70dea3a8a51d6231e4efde15ab8c5c72eed6119a49bc9dad20b770b'


def digest(raw):
    return hashlib.sha256(raw).hexdigest()


def checked_write(path, data):
    if path.exists() and path.read_bytes() != data:
        raise ValueError('Existing source export differs: ' + str(path))
    if not path.exists():
        path.write_bytes(data)


def build(attributes, dol, bundle, roster, plan, output):
    source, executable, bank = attributes.read_bytes(), dol.read_bytes(), bundle.read_bytes()
    if (digest(source), digest(executable), digest(bank)) != (ATTR_SHA, DOL_SHA256, BANK_SHA):
        raise ValueError('Unknown original source revision')
    db = VehicleAttributes(source)
    source_roster = json.loads(roster.read_text())
    source_plan = json.loads(plan.read_text())
    if (source_roster['attributes_sha256'] != ATTR_SHA or
            source_plan['source_sha256']['attributes'] != ATTR_SHA or
            source_plan['source_sha256']['dol'] != DOL_SHA256):
        raise ValueError('Source plan/roster provenance differs')
    names = set(source_roster['profiles'])
    for scene in source_plan['scenes']:
        for actor in scene['actors']:
            physical = db.find('pvehicle', actor['physical_profile'])
            if physical['key'] != int(actor['physical_key'], 16):
                raise ValueError('Source NIS physical identity differs')
            names.add(actor['physical_profile'])
    packages = {p['key']: p for p in body_packages(bank)}
    levels = dict.fromkeys(('tires', 'brakes', 'chassis', 'transmission'), 0)
    rows, bindings = {}, []
    output.mkdir(parents=True, exist_ok=True)
    for name in sorted(names):
        if not re.fullmatch(r'[a-z0-9_-]{1,47}', name):
            raise ValueError('Invalid physical profile basename')
        physical = db.find('pvehicle', name)
        model = db.field_value(physical, 'MODEL')['value']['text']
        package = packages[vlt_hash(model)]
        root = package['bounds'][0]
        start, size = package['source_offset'], package['source_bytes']
        bound = bank[start:start + size]
        if digest(bound) != package['source_sha256']:
            raise ValueError('Source collision package differs')
        offset = root['source_offset']
        half = struct.unpack_from('<3h', bank, offset + 16)
        extra = struct.unpack_from('<3h', bank, offset + 24)
        mass = db.field_value(physical, 'MASS')
        tensor = db.field_value(physical, 'TENSOR_SCALE')
        data = bytearray(128) + struct.pack('<f3f3h2x3h2x', mass['value'],
                                           *tensor['value'][:3], *half, *extra)
        struct.pack_into('<4s7I', data, 0, b'NBI1', 1, len(data), 0,
                         physical['key'], package['key'], 128, 0)
        data[32:64], data[64:96], data[96:128] = (
            bytes.fromhex(ATTR_SHA), bytes.fromhex(digest(bound)), bytes.fromhex(DOL_SHA256))
        struct.pack_into('<I', data, 12, zlib.crc32(data[16:]))
        spec, spec_report = spec_export(db, name)
        dynamics, dynamics_report = dynamics_export(attributes, dol, name, levels)
        owner, owner_report = owner_export(attributes, dol, name, 0)
        bound_name = model.lower()
        if not re.fullmatch(r'[a-z0-9_-]{1,47}', bound_name):
            raise ValueError('Invalid source bounds basename')
        files = {name + '.nbi': bytes(data), name + '.nbs': spec,
                 name + '.ndp': dynamics, name + '.nvp': owner,
                 bound_name + '.bnd': bound}
        for filename, packet in files.items():
            checked_write(output / filename, packet)
        bindings.append((physical['key'], struct.pack('<II48s48s', physical['key'],
                         package['key'], name.encode(), bound_name.encode())))
        rows[name] = {'physical_key': '%08x' % physical['key'], 'model': model,
                      'model_key': '%08x' % package['key'], 'collision_file': bound_name + '.bnd',
                      'files': {n: {'bytes': len(b), 'sha256': digest(b)} for n, b in files.items()},
                      'mass': mass, 'tensor': tensor,
                      'root_source_offset': offset, 'halfextent_mm': half, 'extra_mm': extra,
                      'spec': spec_report, 'dynamics': dynamics_report, 'owner': owner_report}
    bindings.sort()
    if len({k for k, _ in bindings}) != len(bindings):
        raise ValueError('Duplicate source physical key')
    checked_write(output / 'body-bindings.ndb', struct.pack('<4sIII', b'NDB1', 1,
                  len(bindings), 104) + b''.join(b for _, b in bindings))
    report = {'schema': 1, 'attributes_sha256': ATTR_SHA, 'dol_sha256': DOL_SHA256,
              'source_bundle_sha256': BANK_SHA, 'profiles': rows,
              'limits': ['Body/ground placement only; no fabricated traffic powertrain',
                         'Original NIS suspension and vehicle registry still require runtime consumers']}
    checked_write(output / 'manifest.json', (json.dumps(report, indent=2) + '\n').encode())
    print(json.dumps({'profiles': len(rows), 'body_only_traffic': len(names - set(source_roster['profiles']))}))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    for arg in ('attributes', 'dol', 'bundle', 'roster', 'plan', 'output'):
        parser.add_argument('--' + arg, type=Path, required=True)
    build(**vars(parser.parse_args()))
