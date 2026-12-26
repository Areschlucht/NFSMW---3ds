"""Check the packed HOME banner, without relying on preview geometry."""
import math
from pathlib import Path
import struct
import sys


def unpack_banner(raw):
    assert raw[:4] == b'CBMD'
    pos = struct.unpack_from('<I', raw, 8)[0]
    assert raw[pos] == 17
    size = int.from_bytes(raw[pos+1:pos+4], 'little')
    assert 0 < size <= 1024*1024
    pos += 4
    out = bytearray()
    while len(out) < size:
        flags = raw[pos]
        pos += 1
        for bit in range(7, -1, -1):
            if len(out) == size:
                break
            if not flags & (1 << bit):
                out.append(raw[pos])
                pos += 1
                continue
            tag = raw[pos] >> 4
            count = 3 if tag == 0 else 4 if tag == 1 else 2
            code = int.from_bytes(raw[pos:pos+count], 'big')
            pos += count
            distance = (code & 4095) + 1
            length = (code >> 12) + (17 if tag == 0 else 273-65536 if tag == 1 else 1)
            assert distance <= len(out) and len(out)+length <= size
            for _ in range(length):
                out.append(out[-distance])
    return out


def check(data):
    def u(at):
        return struct.unpack_from('<I', data, at)[0]

    def ref(at):
        target = at + struct.unpack_from('<i', data, at)[0]
        assert 0 < target < len(data)
        return target

    assert data[:4] == b'CGFX' and u(12) == len(data)
    assert u(0x1a0) == u(0x1b0) == 2
    assert u(0x9d0) == 3
    for i in range(2):
        mesh = ref(ref(0x1a4)+4*i)
        shape = ref(ref(0x1b4)+4*i)
        assert u(mesh+24) == i and ref(mesh+32) == 0xec
        assert u(shape+44) == 1
        sub = ref(ref(shape+48))
        assert u(sub+8) == i and u(ref(sub+4)) == 0
        face = ref(ref(sub+16))
        desc = ref(ref(face+4))
        start = ref(desc+12)
        assert start % 128 == 0
        if i:
            assert u(desc+8) == 23112*2
            indices = struct.unpack_from('<23112H', data, start)
            assert min(indices) == 4 and max(indices) < u(0xe48)//20
        else:
            assert data[start:start+6] == bytes([0,1,2,1,3,2])
    anim = ref(ref(0x68)+40)
    assert data[anim:anim+4] == b'CANM' and u(anim+16) == 1
    elem = ref(ref(anim+28)+40)
    assert ref(elem+4) == ref(0xf2c) and not u(elem) & (1<<10 | 1<<20)
    segment = ref(ref(elem+36)+20)
    assert u(segment+12) == 5
    keys = [struct.unpack_from('<ff', data, segment+20+i*8) for i in range(5)]
    for i,(frame,yaw) in enumerate(keys):
        assert frame == 90*i and math.isclose(yaw,keys[0][1]+i*math.pi/2,abs_tol=1e-6)


if __name__ == '__main__':
    folder = Path(sys.argv[1])
    payload = unpack_banner((folder/'banner.bnr').read_bytes())
    assert payload == (folder/'banner.cgfx').read_bytes()
    check(payload)
    print('Packed BMW, logo, rigid binding and rotation keys passed')
