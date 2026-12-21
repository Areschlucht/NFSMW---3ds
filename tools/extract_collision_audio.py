"""Read the supplied USA collision stitches and resolve their resident samples."""
import argparse
import hashlib
import json
from pathlib import Path
import struct

CHUNK_SHA = 'd4d3781fbed8876b202b8b9632a4ebd2f46ff0d481654d17aeec89a77f0af98a'
BANK_SHA = '2e604c7f735a6bff3ba7240ecfd3d6af44de67a28b484bc47c4e8d7251e1e43a'
LAYER = struct.Struct('<Bb5HhBB')
FIELDS = ('sample', 'type', 'volume', 'pitch', 'offset', 'azimuth', 'random_volume',
          'random_pitch', 'priority', 'rolloff')


def require(condition, message):
    if not condition:
        raise ValueError(message)


def parse(chunk):
    require(len(chunk) >= 8 and struct.unpack_from('<II', chunk) ==
            (0x8003b500, len(chunk)-8), 'Invalid stitch chunk')
    cursor = 8
    def take(kind, size):
        nonlocal cursor
        require(cursor+8+size <= len(chunk) and
                struct.unpack_from('<II', chunk, cursor) == (kind, size),
                f'Expected {kind:x} at {cursor:x}')
        cursor += 8+size
        return chunk[cursor-size:cursor]

    events = {}
    while cursor < len(chunk):
        header = take(0x3b502, 20)
        name, volume, index, kind, count, pitch, variation = struct.unpack_from('<IHHbBhH', header)
        require(kind == 0 and index < 608 and index not in events and 1 <= count <= 18,
                'Invalid collision header')
        layers = []
        for values in LAYER.iter_unpack(take(0x3b503, count*LAYER.size)):
            layer = dict(zip(FIELDS, values))
            require(layer['sample'] < 171 and not layer['type'] and layer['pitch'] > 0,
                    'Invalid collision layer')
            layer['subsong'] = layer['sample'] + 1
            layers.append(layer)
        events[index] = dict(index=index, name_hash=f'{name:08x}', volume=volume,
                             random_pitch=pitch, random_volume=variation, layers=layers)
    require(len(events) == 608 and sum(len(e['layers']) for e in events.values()) == 3523,
            'Incomplete collision set')
    return [events[i] for i in range(608)]


def extract(bundle, root):
    chunk = bundle.read_bytes()[0x8aab0:0x8aab0+8+0x131b0]
    require(hashlib.sha256(chunk).hexdigest() == CHUNK_SHA, 'Unexpected USA stitch chunk')
    events = parse(chunk)
    bank = (root/'original/958505d0.abk').read_bytes()
    require(hashlib.sha256(bank).hexdigest() == BANK_SHA, 'Unexpected collision bank')
    def word(offset):
        return struct.unpack_from('>I', bank, offset)[0]
    module = word(28)
    table = word(word(module+44) + word(module+60) + 4)
    require(word(table) == 171 and all(bank[table+4+i*12] == 0 and
            word(table+8+i*12) == i+1 for i in range(171)), 'Invalid sample group')
    decoded = json.loads((root/'decoded-manifest.json').read_text())
    source, = [b for b in decoded['banks'] if b['source']['sha256'] == BANK_SHA]
    refs = {layer['subsong'] for e in events for layer in e['layers']}
    require(refs == set(range(1,172)) and len(source['streams']) == 171, 'Incomplete sample coverage')
    for i, row in enumerate(source['streams'], 1):
        path = root/'decoded'/f'958505d0_{i:03d}.wav'
        require(row['index'] == i and hashlib.sha256(path.read_bytes()).hexdigest() == row['sha256'],
                f'Unexpected substream {i}')
    return dict(chunk_sha256=CHUNK_SHA, bank_sha256=BANK_SHA, events=events)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('bundle', 'root', 'output'):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    args.output.write_text(json.dumps(extract(args.bundle,args.root), indent=2))
