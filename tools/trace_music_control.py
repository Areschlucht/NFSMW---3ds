"""Trace MPF control paths against paired USA GameCube MUS stream headers."""
import argparse
import json
import struct
from pathlib import Path

from music_metadata_inspect import STREAM_BYTES, inspect_mpf, require


def choose_branch(edges, control):
    """USA Speed.dol PATHI_nextnode and PATHI_pickclosestbranch."""
    require(edges and 0 <= control <= 127, 'Invalid control or empty branch list')
    for edge in edges:
        if edge[0] <= control <= edge[1]:
            return edge
    # min retains the first edge on ties, matching the strict comparison.
    return min(edges, key=lambda e: min(abs(control-e[0]), abs(control-e[1])))


def trace(path, controls):
    data = path.read_bytes()
    stream = path.with_suffix('.MUS')
    size = STREAM_BYTES[path.stem]
    require(stream.stat().st_size == size, 'Unexpected stream size')
    report = inspect_mpf(data, size)
    events = [r for r in report['events'] if r['key'] == '6e7282']
    require(len(events) == 1 and events[0]['actions'] == 2, 'Unexpected cue')
    actions = struct.unpack_from('>6I', data, events[0]['offset'] + 20)
    require(actions[:5] == (0x12000001, 0x8f000, 0xffffff80, 0x12000001, 0x8c000)
            and actions[5] & 0xffff == 0xff00, 'Unknown entry command')
    current = actions[5] >> 16
    index, _, end = struct.unpack_from('>3I', data, 0x14)
    pointers = [4*x for x in struct.unpack_from(
        f">{report['counts']['nodes']}H", data, index)] + [end]
    samples = struct.unpack_from('>I', data, 0x34)[0]

    def node(i):
        require(0 <= i < len(pointers)-1, 'Invalid target node')
        record = data[pointers[i]:pointers[i+1]]
        require(len(record) >= 16, 'Truncated node')
        return record

    steps = []
    with stream.open('rb') as audio:
        require(audio.read(4).hex() == report['track_checksum_hex'], 'Wrong bank')
        for control in controls:
            require(0 <= control <= 127, 'Control outside 0..127')
            record = node(current)
            require(record[2:4] == b'\x00\x20', 'Unsupported node type')
            edges = list(struct.iter_unpack('>bbH', record[16:]))
            lo, hi, dest = choose_branch(edges, control)
            clip = struct.unpack_from('>H', node(dest))[0] - 1
            require(0 <= clip < report['streamed_sample_count'], 'Non-audio target')
            units, duration = struct.unpack_from('>II', data, samples + 8*clip)
            audio.seek(units*128)
            require(audio.read(4) == b'SCHl', 'Missing stream header')
            steps.append(dict(source=current, control=control, bounds=[lo, hi],
                              target=dest, index=clip, offset=units*128, ms=duration))
            current = dest
    return steps


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('bank', type=Path)
    parser.add_argument('controls', nargs='+', type=int)
    args = parser.parse_args()
    print(json.dumps(trace(args.bank, args.controls), indent=2))
