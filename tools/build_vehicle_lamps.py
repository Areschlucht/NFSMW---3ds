"""Resolve intact GameCube lamp aliases to native tiled textures for each mesh."""
import hashlib
import json
import struct
import zlib

from material_recovery_vehicle import LIGHT_FIELDS, sources, texture_hash
from nfs_tpk import parse
from nfs_huff_reference import decode
from perf_tiling import tiled_rgba8


def build(research, assets, output):
    folder = research / 'all-car-candidates'
    catalog = json.loads((folder / 'manifest.json').read_text())
    entries = {row['candidate_name']: row for row in catalog['entries']}
    output.mkdir(parents=True, exist_ok=True)
    count = 0
    for path in [assets/'body.nfm', *sorted((assets/'cars').glob('*/body.nfm'))]:
        car = 'BMWM3GTRE46' if path.parent == assets else path.parent.name
        mesh = path.read_bytes()
        total, length, crc = struct.unpack_from('<III', mesh, 16)
        if mesh[:4] != b'NFM1' or length != len(mesh)-32 or zlib.crc32(mesh[32:]) != crc:
            raise ValueError(f'Invalid mesh for {car}')
        keys = {struct.unpack_from('<I', mesh, 32+i*16)[0] for i in range(total)}
        aliases = [name for name in LIGHT_FIELDS if texture_hash(name) in keys]
        if not aliases:
            continue
        row = entries[f'CARS\\{car}\\TEXTURES.BIN']
        raw = (folder / row['file']).read_bytes()
        if hashlib.sha256(raw).hexdigest() != row['sha256']:
            raise ValueError(f'Unexpected texture archive for {car}')
        head, rear = sources(car)
        # NLT1 slot order is shared with rockport_lamps.h.
        slots = []
        for prefix, key in [('HEADLIGHT', head['_ON']), ('HEADLIGHT_GLASS', head['_GLASS_ON']),
                            ('BRAKELIGHT', rear['_OFF']), ('BRAKELIGHT_GLASS', rear['_GLASS_OFF']),
                            ('BRAKELIGHT', rear['_ON']), ('BRAKELIGHT_GLASS', rear['_GLASS_ON'])]:
            slots.append(f'{key:08x}' if any(n.rsplit('_', 1)[0] == prefix for n in aliases) else None)
        textures = {r['hash']: r for r in parse(raw, decode, wanted_hashes=set(slots)-{None})}
        header = bytearray(struct.pack('<4sI', b'NLT1', crc))
        pixels = bytearray()
        for key in slots:
            if key is None:
                header.extend(bytes(4))
                continue
            if key not in textures:
                raise ValueError(f'{car} missing {key}')
            t = textures[key]
            header.extend(struct.pack('<HH', t['width'], t['height']))
            pixels.extend(tiled_rgba8(t['rgba'], t['width'], t['height']))
        (output / (car+'.nlt')).write_bytes(header + pixels)
        count += 1
    return count
