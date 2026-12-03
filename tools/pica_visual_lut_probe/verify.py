#!/usr/bin/env python3
"""Check isolated GPU byte-ramp dumps; no original game data is used."""
import argparse
import hashlib
import json
from pathlib import Path
import struct


def f32(value):
    return struct.unpack('<f', struct.pack('<f', value))[0]


def expected_lookup():
    # Emulated PICA float path. Distinct indices are separated by >=1/255;
    # ordinary shader float rounding cannot cross the next index boundary.
    entries = []
    for value in range(256):
        normal = f32(f32(value/127.5)-1)
        scaled = f32(normal*128)
        index = max(-128, min(127, int(scaled//1))) & 255
        assert index == ((value-128) & 255)
        entries.append(index)
    assert len(set(entries)) == 256
    # A centered 12-bit code reaches every requested output byte using the
    # current Azahar lighting conversion floor(clamp(value/4095)*255).
    for value in range(256):
        code = 4095 if value == 255 else ((value*4+1)*4095+1019)//1020
        assert int(f32(f32(code/4095)*255)) == value


def verify(directory):
    expected_lookup()
    files = ('pica-lut-probe-linear.bin', 'pica-lut-probe-neutral.bin',
             'pica-lut-probe-restored.bin')
    neutral = (directory/files[1]).read_bytes()
    assert len(neutral) == 256*8*4
    observed_inputs = set()
    for pixel in range(256*8):
        value = neutral[pixel*4+1]
        assert neutral[pixel*4:pixel*4+4] == bytes((255,value,value,value))
        observed_inputs.add(value)
    assert observed_inputs == set(range(256))
    reports = []
    for name in files:
        raw = (directory/name).read_bytes()
        assert len(raw) == 256*8*4
        for row in range(8):
            for column in range(256):
                value = neutral[(row*256+column)*4+1]
                # Display-transfer RGBA8 memory is A,B,G,R.
                expected = (255, value, value, value) if 'neutral' in name else (
                    255, 85, 255-value, (value*73+19) % 256)
                actual = tuple(raw[(row*256+column)*4:(row*256+column+1)*4])
                if actual != expected:
                    raise AssertionError((name, row, value, actual, expected))
        reports.append(dict(file=name, sha256=hashlib.sha256(raw).hexdigest(),
                            pixels_compared=256*8, components_compared=256*8*4))
    assert (directory/files[0]).read_bytes() == (directory/files[2]).read_bytes()
    source = directory/'pica-source-responses.bin'
    if source.is_file():
        responses = source.read_bytes()
        assert len(responses) == 5*512
        for profile in range(5):
            name = f'pica-lut-source-{profile}.bin'
            raw = (directory/name).read_bytes()
            assert len(raw) == 256*8*4
            for row in range(8):
                for column in range(256):
                    value = neutral[(row*256+column)*4+1]
                    expected = (255,85,responses[profile*512+256+value],responses[profile*512+value])
                    actual = tuple(raw[(row*256+column)*4:(row*256+column+1)*4])
                    assert actual == expected, (name,row,value,actual,expected)
            reports.append(dict(file=name, sha256=hashlib.sha256(raw).hexdigest(),
                                pixels_compared=256*8, components_compared=256*8*4))
    return dict(schema=1, purpose='PICA dependent byte LUT capability, not complete original visual treatment',
                unique_input_bytes=256, independent_output_byte_functions=2,
                signed_lut_index='(input-128)&255', interpolation_difference=0,
                identity_quaternion=True, normal_z_from_texture=True,
                light_vector=[0, 0, 1], lut_input='signed LN',
                rgba_memory_order='ABGR', runtime='Azahar isolated PICA rendering',
                physical_hardware_checked=False, neutral_restore_exact=True,
                reports=reports)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('dump_directory', type=Path)
    parser.add_argument('--report', type=Path)
    args = parser.parse_args()
    report = verify(args.dump_directory)
    text = json.dumps(report, indent=2)+'\n'
    if args.report:
        args.report.write_text(text)
    print(text, end='')
