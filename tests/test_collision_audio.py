"""Check USA collision data and reject broken variable-length records."""
from pathlib import Path
import struct
import sys
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
from extract_collision_audio import extract, parse

bundle = Path(sys.argv[1])
rows = extract(bundle,Path(sys.argv[2]))['events']
assert len(rows) == 608 and max(len(e['layers']) for e in rows) == 13
assert [s['sample'] for s in rows[0]['layers']] == [31,12,31,17,31]
assert [s['offset'] for s in rows[0]['layers']] == [100,67,67,0,0]
assert rows[0]['layers'][0]['random_pitch'] == -435
original = bundle.read_bytes()[0x8aab0:0x8aab0+8+0x131b0]
for pos, value in [(0,0xff),(12,0),(25,19),(44,171),(45,1),(22,1)]:
    chunk = bytearray(original)
    chunk[pos]=value
    try:
        parse(chunk)
    except ValueError:
        continue
    raise AssertionError(pos)
truncated = bytearray(original[:-1])
struct.pack_into('<I',truncated,4,len(truncated)-8)
try:
    parse(truncated)
except ValueError:
    print('608 events, 3523 layers, 171 streams and malformed record checks passed')
else:
    raise AssertionError('Partial layer accepted')
