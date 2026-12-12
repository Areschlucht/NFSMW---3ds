#!/usr/bin/env python3
"""ASan/UBSan native NFR1 checks against private converted original resources."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import tempfile


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('resources', type=Path, help='Private bank containing manifest.json and resources/*.nfr')
    parser.add_argument('--report', type=Path, help='Optional private JSON validation report')
    args = parser.parse_args()
    manifest = json.loads((args.resources/'manifest.json').read_text())
    rows = sorted(manifest['files'], key=lambda row: row['file'])
    if not rows:
        raise ValueError('No converted resources in manifest')
    paths = []
    for row in rows:
        path = args.resources/row['file']
        raw = path.read_bytes()
        if hashlib.sha256(raw).hexdigest() != row['sha256'] or len(raw) != row['bytes']:
            raise ValueError('Private converted resource differs: '+str(path))
        paths.append(path.resolve())
    root = Path(__file__).resolve().parents[1]
    with tempfile.TemporaryDirectory(prefix='mw-feng-resource-') as temporary:
        binary = Path(temporary)/'verify-resource'
        command = ['cc', '-std=c11', '-O1', '-g', '-Wall', '-Wextra', '-Werror', '-pedantic',
                   '-fsanitize=address,undefined', '-fno-omit-frame-pointer', '-no-pie',
                   '-I'+str(root/'include'), str(root/'tests/test_feng_resource.c'),
                   str(root/'source_bmw/mw_feng_resource.c'), '-o', str(binary)]
        subprocess.run(command, check=True)
        result = subprocess.run([str(binary), *map(str, paths)], check=True, text=True, capture_output=True)
    lines = result.stdout.splitlines()
    if len(lines) != len(rows)+1 or not lines[-1].startswith('PASS '):
        raise AssertionError('Unexpected native resource validation output')
    source_ids = {'GLOBALA': 1, 'GLOBALB': 2, 'FRONTB': 3}
    for row, line in zip(rows, lines):
        label, key, *fields = line.split()
        values = list(map(int, fields))
        expected = [row['width'], row['height'], row['alpha_test_mode'], row['blend_mode'],
                    source_ids[row['source']], row['width']*row['height']*4, row['bytes']]
        if label != 'resource' or key != row['texture_hash'] or values != expected:
            raise AssertionError((row['file'], line, expected))
    _, files, payloads, truncations = lines[-1].split()
    report = {'schema': 1, 'files': int(files), 'payload_bytes': int(payloads),
              'truncated_inputs_rejected': int(truncations), 'native_manifest_metadata_mismatches': 0,
              'sanitizers': ['address', 'undefined'], 'malformed_checks': [
                  'exact header-prefix allocations and all actual-file truncations',
                  'null arguments, wrong expected key and maximum size bounds',
                  'unaligned valid files', 'invalid dimensions and overflow-sized declarations',
                  'CRC-valid field, source-identity and reserved-byte mutations',
                  'payload corruption and output preservation on every failure'],
              'limits': ['No 3DS GPU upload or hardware performance test.',
                         'CRC is not authentication; runtime does not recompute original RGBA SHA256.']}
    if report['files'] != len(rows):
        raise AssertionError('Native file count differs')
    if args.report:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(report, indent=2)+'\n')
    print(json.dumps(report))


if __name__ == '__main__':
    main()
