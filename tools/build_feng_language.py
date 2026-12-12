#!/usr/bin/env python3
"""Convert original English packed strings through their original histogram.

Source/output contain original text and remain private. No replacement labels.
"""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import zlib
from race_display_text import language_entries, ENGLISH_SHA256


def unpack_string(packed, table):
    result = []
    at = 0
    while at < len(packed):
        code = packed[at]; at += 1
        if code & 128:
            value = table[code]
            if value > 127:
                code = value
            elif value:
                if at >= len(packed):
                    raise ValueError('Truncated original two-byte string code')
                second = packed[at]; at += 1
                index = value*128+second-128
                if second & 128:
                    if not 0 <= index < len(table):
                        raise ValueError('Original histogram index exceeds table')
                    code = table[index]
                else:
                    code = 0
            # Original8015cf0c branches with r9 unchanged for lookup zero.
            # Recovered source incorrectly makes it zero/underscore here.
            if not code:
                code = 95
        result.append(code)
    return result


def build_feng_language(raw):
    entries = language_entries(raw)
    hist = struct.unpack_from('<I', raw, 8)[0]+8
    count = struct.unpack_from('<I', raw, hist)[0]
    if count < 256 or count > 3072 or hist+4+count*2 > len(raw):
        raise ValueError('Invalid original histogram')
    table = struct.unpack_from('<'+str(count)+'H', raw, hist+4)
    start = 64+len(entries)*12
    out = bytearray(start)
    struct.pack_into('<4s7I', out, 0, b'NLL1', 1, 0, 0, len(entries), 64, 12, start)
    out[32:64] = bytes.fromhex(ENGLISH_SHA256)
    for i, (key, entry) in enumerate(entries.items()):
        codes = unpack_string(entry['raw'], table)
        if len(codes) > 32768:
            raise ValueError('Original text exceeds supported bound')
        struct.pack_into('<3I', out, 64+i*12, key, len(out), len(codes))
        out.extend(struct.pack('<'+str(len(codes)+1)+'H', *codes, 0))
    struct.pack_into('<II', out, 8, len(out), zlib.crc32(out[16:]))
    return bytes(out)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('english', type=Path); p.add_argument('output', type=Path)
    a = p.parse_args(); out = build_feng_language(a.english.read_bytes())
    a.output.parent.mkdir(parents=True, exist_ok=True); a.output.write_bytes(out)
    print(json.dumps({'bytes': len(out), 'strings': struct.unpack_from('<I', out, 16)[0],
                      'sha256': hashlib.sha256(out).hexdigest()}))


if __name__ == '__main__':
    main()
