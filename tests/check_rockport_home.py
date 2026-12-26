"""Read back a private HOME Menu build. Run with the directory holding banner.bnr."""
import struct
import sys
from pathlib import Path


def decompress(src):
    assert src[0] == 17
    length = int.from_bytes(src[1:4], 'little')
    data = bytearray()
    cursor = 4
    while len(data) < length:
        flags = src[cursor]
        cursor += 1
        for bit in range(7, -1, -1):
            if len(data) == length:
                break
            if flags & (1 << bit):
                code = src[cursor] >> 4
                size = 3 if code == 0 else 4 if code == 1 else 2
                token = int.from_bytes(src[cursor:cursor+size], 'big')
                cursor += size
                distance = (token & 4095) + 1
                count = (token >> 12) + 17 if code == 0 else (
                    ((token >> 12) & 65535) + 273 if code == 1 else code + 1)
                for _ in range(count):
                    data.append(data[-distance])
            else:
                data.append(src[cursor])
                cursor += 1
    assert len(data) == length
    return data


def check(folder):
    icon = (folder/'icon.icn').read_bytes()
    assert len(icon) == 0x36c0 and icon[:4] == b'SMDH'
    banner = (folder/'banner.bnr').read_bytes()
    assert banner[:4] == b'CBMD'
    data = decompress(banner[struct.unpack_from('<I', banner, 8)[0]:])
    assert data == (folder/'banner.cgfx').read_bytes()

    def word(offset):
        return struct.unpack_from('<I', data, offset)[0]

    def ptr(offset):
        return (offset + word(offset)) & 0xffffffff

    assert data[:4] == b'CGFX' and word(12) == len(data)
    assert data[20+word(24):24+word(24)] == b'IMAG'
    anim = ptr(ptr(0x68)+40)
    assert data[anim:anim+4] == b'CANM' and word(anim+16) == 1
    elem = ptr(ptr(anim+28)+40)
    assert word(elem+16) == 5
    curve = ptr(elem+36)
    _, start, duration, end = struct.unpack_from('<4f', data, curve+44)
    assert duration == 360 and abs(end-start-6.283185) < 0.00001
    logo, car = ptr(ptr(0xd78)), ptr(ptr(0xd78)+4)
    assert word(logo+8) == 0 and word(car+8) == 1
    assert word(logo+60) == 6 and word(car+60) % 6 == 0
    idx = data[ptr(car+64):ptr(car+64)+word(car+60)]
    assert all(4 <= i < word(0xe48)//20 for i, in struct.iter_unpack('<H',idx))
    assert ptr(0x1054)+word(0x1050) == len(data)
    assert word(0x1050) == 512*256*2
    assert data[ptr(0x1054)] & 15 == 0
    print('Verified icon, CBMD round trip, animation, geometry and transparent atlas')


if __name__ == '__main__':
    check(Path(sys.argv[1]))
