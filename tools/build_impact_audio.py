"""Pack the verified USA stitch layers and original mono collision samples."""
from pathlib import Path
import struct
import sys
import wave
import zlib
from extract_collision_audio import extract, require


def build(bundle, root, target):
    events = extract(bundle, root)['events']
    starts = [0]
    layers = bytearray()
    for event in events:
        require(event['volume'] == 32767 and not event['random_pitch'] and
                not event['random_volume'], 'Unexpected event modulation')
        for layer in event['layers']:
            layers.extend(struct.pack('<Bb5HhBB', *(layer[k] for k in (
                'sample', 'type', 'volume', 'pitch', 'offset', 'azimuth',
                'random_volume', 'random_pitch', 'priority', 'rolloff'))))
        starts.append(len(layers)//16)
    samples = [0]
    pcm = bytearray()
    for i in range(1, 172):
        with wave.open(str(root/'decoded'/f'958505d0_{i:03d}.wav'), 'rb') as f:
            require((f.getframerate(), f.getnchannels(), f.getsampwidth()) == (32028, 1, 2),
                    'Unexpected collision format')
            data = f.readframes(f.getnframes())
            require(len(data) == 2*f.getnframes(), 'Truncated sample')
            pcm.extend(data)
            samples.append(len(pcm)//2)
    require(samples[-1] == 1202990, 'Unexpected sample count')
    payload = struct.pack('<609H172I', *starts, *samples) + layers + pcm
    target.parent.mkdir(parents=True, exist_ok=True)
    target.write_bytes(struct.pack('<4sII', b'NIP1', len(payload), zlib.crc32(payload)) + payload)


if __name__ == '__main__':
    build(*(Path(p) for p in sys.argv[1:]))
