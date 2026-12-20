"""Compare disc section locations and installed map payloads."""
import csv
from pathlib import Path
import struct
import sys
import zlib


def require(ok, label):
    if not ok:
        raise ValueError(label)


def verify(f, offset, length, crc):
    f.seek(offset)
    data = f.read(length)
    require(length and len(data) == length and zlib.crc32(data) == crc,
            (f.name, offset, length))


def check(root, catalog):
    with catalog.open(encoding='utf-8-sig') as f:
        rows = list(csv.DictReader(f))
    source = {int(r['id']): (int(r['offset']), int(r['bytes'])) for r in rows}
    data = (root/'world-streaming.bin').read_bytes()
    count, = struct.unpack_from('<I', data, 12)
    require(data[:4] == b'WST1' and count == len(source) == len(rows), 'section count')
    index = {i: (off, size) for i, _, off, size in
             struct.iter_unpack('<HHII', data[128:128+12*count])}
    require(index == source, 'section locations')
    scenes = set()
    with (root/'world.mwp').open('rb') as f:
        h = f.read(128)
        require(h[:4] == b'MWP1' and h[32:64] == data[64:96], 'scene source')
        entries, crc = struct.unpack_from('<II', h, 16)
        table = f.read(entries*64)
        require(zlib.crc32(table) == crc, 'scene index')
        for kind, i, off, size, crc in struct.iter_unpack('<II32xIII12x', table):
            verify(f, off, size, crc)
            if kind == 2:
                scenes.add(i)
    require(source.keys() <= scenes, 'missing scene')
    with (root/'world.nwc').open('rb') as f:
        h = f.read(64)
        require(h[:4] == b'NWC1' and h[32:64] == data[64:96], 'collision source')
        packages, = struct.unpack_from('<I', h, 8)
        table = f.read(32*packages)
        require(packages and len(table) == 32*packages, 'collision index')
        for off, size, crc in struct.iter_unpack('<4xII4xI12x', table):
            verify(f, off, size, crc)
    print(count, 'sections,', entries, 'scene pack entries,', packages, 'collision packages')


if __name__ == '__main__':
    check(Path(sys.argv[1]), Path(sys.argv[2]))
