#!/usr/bin/env python3
"""Convert the four USA interactive score banks into numbered stereo NAG clips."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import tempfile
import wave

from build_game_audio import encode
from build_music_audio import digest
from extract_music_streams import inspect_segments
from music_metadata_inspect import require


def convert(source, output, decoder):
    original = json.loads((source / 'validation.json').read_text())['maps']
    banks = {}
    output.mkdir(parents=True, exist_ok=True)
    for i in range(1, 5):
        name = f'MW_MUS_{i}'
        hashes = original[name]['sha256']
        mus = source / f'{name}.MUS'
        mpf = source / f'{name}.MPF'
        require(digest(mus) == hashes['MUS'] and digest(mpf) == hashes['MPF'],
                f'Source bank changed: {name}')
        _, segments, _ = inspect_segments(mus, mpf.read_bytes())
        clips = []
        with mus.open('rb') as stream:
            for segment in segments:
                stem = f"{name.lower()}_{segment['index']:03d}"
                stream.seek(segment['offset'])
                raw = stream.read(segment['bytes'])
                require(len(raw) == segment['bytes'], f'Truncated segment: {stem}')
                with tempfile.TemporaryDirectory() as temp:
                    ea = Path(temp) / f'{stem}.asf'
                    wav = ea.with_suffix('.wav')
                    ea.write_bytes(raw)
                    subprocess.run([str(decoder), '-i', '-o', str(wav), str(ea)],
                                   check=True, stdout=subprocess.DEVNULL)
                    with wave.open(str(wav), 'rb') as decoded:
                        require(decoded.getnframes() == segment['samples'] and
                                decoded.getframerate() == segment['sample_rate'] and
                                decoded.getnchannels() == segment['channels'],
                                f'Decoded audio disagrees with SCHl: {stem}')
                    target = output / f'{stem}.nag'
                    entry = encode(wav, target, hashlib.sha256(raw).hexdigest())
                    require(digest(target) == entry['sha256'], f'Bad output: {stem}')
                    entry.update(source_index=segment['index'], source_offset=segment['offset'],
                                 source_bytes=segment['bytes'])
                    clips.append(entry)
        banks[name] = dict(source_mpf_sha256=hashes['MPF'], source_mus_sha256=hashes['MUS'],
                           clips=clips, total_frames=sum(c['frames'] for c in clips),
                           total_bytes=sum(c['bytes'] for c in clips))
        print(name, len(clips), 'clips,', banks[name]['total_bytes'], 'bytes', flush=True)
    return dict(schema=1, banks=banks)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source', type=Path, required=True, help='Validated MPF/MUS directory')
    parser.add_argument('--output', type=Path, required=True, help='Native music directory')
    parser.add_argument('--decoder', type=Path, required=True, help='vgmstream-cli path')
    parser.add_argument('--manifest', type=Path, required=True)
    args = parser.parse_args()
    report = convert(args.source, args.output, args.decoder)
    args.manifest.write_text(json.dumps(report, indent=2) + '\n')
