"""Check staged race snapshots against the Career and Explore group masks."""
import json
from pathlib import Path
import struct
import sys
import zlib


def verify(root):
    packaged = {r["path"] for r in json.loads(
        (root / "integration-assets.json").read_text())["files"]}

    def mask(path, district, event=0):
        assert path in packaged, path
        raw = (root / path).read_bytes()
        assert raw[:4] == b"NWS1"
        assert struct.unpack_from("<III", raw, 8) == (
            len(raw), zlib.crc32(raw[16:]), district)
        assert struct.unpack_from("<I", raw, 36)[0] == event
        return int.from_bytes(raw[128:640], "little")

    city = mask("exploration.nws", 1)
    restricted = mask("career-worlds/career-bin16.nws", 16)
    assert city != restricted
    for event in (0x42938CE2, 0xD348F2CD, 0x6DDD8383, 0x9F60A40E, 0xF7E4440A):
        opened = mask(f"race-state/bin1/{event:08x}.nws", 1, event)
        closed = mask(f"race-state/bin16/{event:08x}.nws", 16, event)
        # Keep the race gates while changing only the district groups.
        assert opened != city
        assert opened ^ city == closed ^ restricted


if __name__ == "__main__":
    verify(Path(sys.argv[1]))
