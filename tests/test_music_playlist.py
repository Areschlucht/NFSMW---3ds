"""Cross-check runtime rotation against US GameCube fixed ATTRIBUTES and MW_MUSIC.MPF."""
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools"))
from music_metadata_inspect import event_records


def verify(attributes, music):
    def node(index):
        offset = 4 * struct.unpack_from(">H", music, 72 + 2 * index)[0]
        return music[offset:offset + 20]

    assert music[:6] == b"PFDx\x05\x01"
    directory = event_records(music)
    flags = {}
    # USA fixed music records. DefPlay is a string pointer at +12.
    for offset in range(137152, 139024, 72):
        ptr = struct.unpack_from(">I", attributes, offset + 12)[0]
        mode = attributes[ptr:attributes.index(b"\0", ptr)]
        key = attributes[offset + 65:offset + 68]
        events = [row["offset"] + 12 for row in directory if row["key"] == key.hex()]
        assert len(events) == 1
        entry = struct.unpack_from(">H", music, events[0]+28)[0]
        branch = struct.unpack_from(">H", node(entry), 18)[0]
        clip = struct.unpack_from(">H", node(branch))[0] - 1
        assert 1 <= clip <= 26 and clip not in flags
        flags[clip] = mode

    with tempfile.TemporaryDirectory() as tmp:
        binary = Path(tmp)/"rotation"
        subprocess.run(["cc", "-Iinclude", "-x", "c", "-", "-o", binary],
                       input=b'''#include "mw_music_playlist.h"
#include <stdio.h>
int main(void){
    for(int drive=0;drive<2;drive++)
        for(unsigned i=0;i<27;i++)printf("%u\\n",mw_music_next(i,drive));
}''', check=True)
        results = list(map(int, subprocess.check_output([binary]).split()))
    for index, mode in enumerate((b"FE", b"IG")):
        eligible = sorted(i for i, flag in flags.items() if flag in (mode, b"AL"))
        assert eligible
        for current in range(27):
            expected = next((x for x in eligible if x > current), eligible[0])
            assert results[index*27+current] == expected, (mode,current,expected)
        print(mode, eligible)


if __name__ == "__main__":
    verify(Path(sys.argv[1]).read_bytes(), Path(sys.argv[2]).read_bytes())
