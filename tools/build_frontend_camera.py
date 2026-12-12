#!/usr/bin/env python3
"""Convert original frontend orbit/timing attributes into bounded NFA1 records.

Input is frontend_scene_reference.py's SHA-pinned private evidence report.
No replacement artwork, camera tuning or executable instructions are generated.
"""
import argparse
import json
import math
from pathlib import Path
import struct
import zlib
from build_frontend_scene import HASHES


def build_frontend_camera(report):
    if report['schema'] != 1 or report['source_sha256'] != HASHES:
        raise ValueError('Frontend reference source identity differs')
    cameras = report['cameras']
    if len(cameras) != 18:
        raise ValueError('Unexpected source camera count')
    out = bytearray(192 + 18 * 96)
    struct.pack_into('<4s6I', out, 0, b'NFA1', 1, len(out), 0, 18, 192, 96)
    for i, value in enumerate(HASHES.values()):
        out[40+i*32:72+i*32] = bytes.fromhex(value)
    keys = set()
    for i, (name, camera) in enumerate(sorted(cameras.items())):
        label = name.encode('ascii')
        if not label or len(label) >= 48 or any(not (97 <= c <= 122 or 48 <= c <= 57 or c == 95) for c in label):
            raise ValueError('Invalid source camera name')
        fields = camera['fields']
        def value(key):
            return fields[key]['value']
        data = [value(k) for k in ('cam_orbit_vertical', 'cam_orbit_horizontal',
                'cam_orbit_radius', 'cam_roll_angle', 'cam_fov', 'cam_lookat_x',
                'cam_lookat_y', 'cam_lookat_z', 'cam_anim_speed', 'cam_damping')]
        periods, key = value('cam_periods'), int(camera['collection_key'], 16)
        if not all(math.isfinite(x) for x in data) or not key or key in keys:
            raise ValueError('Invalid source camera values')
        if (abs(data[0]) > 1440 or abs(data[1]) > 1440 or not 0 < data[2] <= 10000 or
            abs(data[3]) > 1440 or not 1 < data[4] < 179 or not 0 <= data[8] <= 60 or
            not 0 <= data[9] <= 100 or not isinstance(periods, int) or not 0 <= periods <= 32):
            raise ValueError('Unsupported source camera domain')
        keys.add(key)
        struct.pack_into('<48s10fiI', out, 192+i*96, label, *data, periods, key)
    struct.pack_into('<I', out, 12, zlib.crc32(out[16:]))
    return bytes(out)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('reference', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    packed = build_frontend_camera(json.loads(args.reference.read_text()))
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_bytes(packed)
    print(json.dumps({'bytes': len(packed), 'cameras': 18}))


if __name__ == '__main__':
    main()
