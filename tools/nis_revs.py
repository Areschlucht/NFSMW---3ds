"""Pack US opening-scene engine curves using the original 16-slot reader."""
import hashlib
import math
import struct
from pathlib import Path

# Offset in ZZDATA1 and source SHA-256. No arbitrary scene substitutions.
SCENES = {
    "GenericStart": (300738560, 2308, "4aafb341025e01f85522314a1e099c03997bbd0aca1e74759d658d8fee0caec5"),
    "IntroNis04": (300775424, 15244, "b2e7476becce37cd0967d329177974bae9f811a7e94cb0b642d97b7ec96f4361"),
    "IntroNis05": (300791808, 13720, "838c913cb290b25729e3ec916145fa63111f2e72b393d8a31484cf1abd3c7666"),
    "IntroNis10": (300830720, 5572, "9a98092bb93da24a31441d970de615412e19a2b892e973de54bc5933cf647d3a"),
}


def stage(archive, dest):
    dest.mkdir(exist_ok=True, parents=True)
    with archive.open('rb') as f:
        for scene, (offset, size, expected) in SCENES.items():
            f.seek(offset)
            data = f.read(size)
            if hashlib.sha256(data).hexdigest() != expected:
                raise ValueError(f'Wrong rev source for {scene}')
            at = 0
            for slot in range(16):
                count, = struct.unpack_from('<I',data,at)
                at += 4
                end = at + count*12
                if end > len(data) or count > 4096:
                    raise ValueError(scene)
                if slot == 0:
                    previous = 0
                    for time,rpm,torque in struct.iter_unpack('<fii',data[at:end]):
                        if not (math.isfinite(time) and time>=previous and 0<rpm<=20000 and 0<=torque<=100):
                            raise ValueError(scene)
                        previous = time
                    if count < 2:
                        raise ValueError(scene)
                    payload = data[:end]
                at = end
            (dest/(scene+'.rev')).write_bytes(payload)


if __name__ == '__main__':
    import sys
    stage(Path(sys.argv[1]), Path(sys.argv[2]))
