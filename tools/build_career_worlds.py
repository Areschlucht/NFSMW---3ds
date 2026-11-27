#!/usr/bin/env python3
"""Export every original career tier's world activation, without game assets in Git."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import sys

from build_free_roam_activation import build


def write_checked(path, data):
    path.parent.mkdir(parents=True, exist_ok=True)
    if path.exists() and path.read_bytes() != data:
        raise ValueError('Existing source export differs: ' + str(path))
    if not path.exists():
        path.write_bytes(data)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('catalog', 'groups', 'dol', 'stream', 'scene', 'output'):
        parser.add_argument('--' + name, type=Path, required=True)
    args = parser.parse_args()
    catalog = json.loads(args.catalog.read_text())
    groups = json.loads(args.groups.read_text())
    dol = args.dol.read_bytes()
    rows = []
    for tier in range(1, 17):
        plan = build(catalog, groups, dol, args.stream, args.scene, tier)
        plan_path = args.output / 'plans' / ('bin%d.json' % tier)
        write_checked(plan_path, (json.dumps(plan, indent=2) + '\n').encode())
        native = args.output / ('career-bin%d.nws' % tier)
        subprocess.run([
            sys.executable, str(Path(__file__).with_name('build_world_state.py')),
            '--plan', str(plan_path), '--stream', str(args.stream),
            '--output', str(native),
        ], check=True)
        data = native.read_bytes()
        rows.append({'bin': tier, 'file': native.name, 'bytes': len(data),
                     'sha256': hashlib.sha256(data).hexdigest()})
    write_checked(args.output / 'manifest.json',
                  (json.dumps({'schema': 1, 'worlds': rows}, indent=2) + '\n').encode())


if __name__ == '__main__':
    main()
