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
    events = {int(Path(path).stem, 16) for path in packaged
              if path.startswith("race-state/bin") and path.endswith(".nws")}
    assert len(events) >= 102
    for district in range(1, 17):
        base = mask(f"career-worlds/career-bin{district}.nws", district)
        for event in events:
            opened = mask(f"race-state/bin1/{event:08x}.nws", 1, event)
            staged = mask(f"race-state/bin{district}/{event:08x}.nws", district, event)
            # The event must retain exactly its own race groups.
            assert opened != city
            assert opened ^ city == staged ^ base, (district, hex(event))


if __name__ == "__main__":
    verify(Path(sys.argv[1]))
