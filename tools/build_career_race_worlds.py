#!/usr/bin/env python3
"""Export original race activation over each of the sixteen career tier bases.

Includes Lap Knockout. Outputs are private native data, never release packages.
Each overlay uses the same source group/reflection consumers as the verified
single-tier exporter. Original event application is checked once per course.
"""
import argparse
import hashlib
import json
from pathlib import Path

from build_race_activation import (EventLoopReference, EntryPrefixReference,
                                   load_sources, materialize, supported)
from build_race_world_states import pack


def write_checked(path, data):
    path.parent.mkdir(parents=True, exist_ok=True)
    if path.exists() and path.read_bytes() != data:
        raise ValueError('Existing source export differs: ' + str(path))
    if not path.exists():
        path.write_bytes(data)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    for name in ('catalog', 'groups', 'dol', 'stream', 'bases', 'output'):
        p.add_argument('--' + name, type=Path, required=True)
    args = p.parse_args()
    catalog = json.loads(args.catalog.read_text())
    activation = json.loads(args.groups.read_text())
    events = [e for e in catalog['race_definition_candidates'] if supported(e)]
    if not events:
        raise ValueError('No source routes')
    dol = args.dol.read_bytes()
    reference, entry = EventLoopReference(dol), EntryPrefixReference(dol)
    with args.stream.open('rb') as f:
        source_digest = hashlib.file_digest(f, 'sha256').digest()
    all_rows = []
    for tier in range(1, 17):
        base = json.loads((args.bases / ('bin%d.json' % tier)).read_text())
        if base['summary']['bin_index'] != tier:
            raise ValueError('Tier identity differs')
        groups, members, records = load_sources(base, activation, args.stream)
        rows = []
        for event in events:
            plan = materialize(event, base, groups, members, records)
            if tier == 1:
                reference.apply(plan['event_operations'])
                entry.enter(plan['source_id'])
            data = pack(plan, base['summary'], args.stream, source_digest)
            name = 'bin%d/%s.nws' % (tier, plan['event_key'])
            write_checked(args.output / name, data)
            rows.append({'event': plan['event_key'], 'path': name,
                         'bytes': len(data), 'sha256': hashlib.sha256(data).hexdigest(),
                         'mirrors': plan['transform_mutation_count']})
        all_rows.extend(rows)
        print(json.dumps({'tier': tier, 'courses': len(rows)}), flush=True)
    write_checked(args.output / 'manifest.json', (json.dumps({
        'schema': 1, 'source_stream_sha256': source_digest.hex(),
        'original_event_cases': len(events), 'original_entry_cases': len(events),
        'tiers': 16, 'states': all_rows}, indent=2) + '\n').encode())


if __name__ == '__main__':
    main()
