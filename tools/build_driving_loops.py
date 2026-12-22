"""Export USA siren, skid, wind and nitrous loops from resident banks."""
import argparse
import hashlib
import json
from pathlib import Path
import struct
from build_game_audio import encode

LOOPS = (
    ('traffic', 'a8356c29', 1, 'cf334d0911a33afb9de2f9175a097fd4a331e1102c9221886d35f3c53e6785ed'),
    ('wind', '7d3f6d5b', 1, '02d71dff58a722808600b687bb57aeb2406ecbc99f4bd246435b9b5f9a6ec937'),
    ('nitrous', '361edd2d', 1, '4b43be9d5c66b08bf2489be2e0b7e5aed37c280373aa31130a5343b4ff8d35d6'),
    ('siren', '1553ffcb', 3, 'ee061bc1ffe6899edaca6e60f146ebed9fa780322087f3f92071e090d56a12f3'),
    ('skid', '2d25da44', 4, '56f6763d52cc3b3b21269b3b15c7c0fedca8e130de1b374a0f50758bd2fcdecc'),
)


def build(root, output):
    banks = json.loads((root/'decoded-manifest.json').read_text())['banks']
    for name, key, sample, digest in LOOPS:
        bank, = [b for b in banks if b['source']['hash'] == key]
        data = (root/'original'/f'{key}.abk').read_bytes()
        if hashlib.sha256(data).hexdigest() != digest:
            raise ValueError(f'Unexpected {name} bank')
        def word(offset):
            return struct.unpack_from('>I', data, offset)[0]
        module = word(28)
        table = word(word(module+44) + word(module+60) + 4)
        ids = [word(table+8+i*12) for i in range(word(table))]
        if ids != list(range(1, {'traffic': 3, 'nitrous': 4}.get(name, 6))):
            raise ValueError('Unexpected resident sample group')
        index = ids.index(sample)+1
        stream, = [s for s in bank['streams'] if s['index'] == index]
        wav = root/'decoded'/f'{key}_{index:03d}.wav'
        if hashlib.sha256(wav.read_bytes()).hexdigest() != stream['sha256']:
            raise ValueError(f'Unexpected {name} PCM')
        clip = encode(wav, output/f'{name}.nag', digest,
                      loop_start=stream['loop_start'], loop_end=stream['loop_end'])
        if (clip['frames'], clip['sample_rate'], clip['original_channels']) != (
                stream['frames'], stream['rate'], 1):
            raise ValueError(f'Unexpected {name} layout')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('root', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    build(args.root, args.output)
