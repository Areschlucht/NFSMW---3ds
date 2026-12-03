#!/usr/bin/env python3
"""Compare exported sky corners to original source strips, then native admission.

Usage: python tests/test_original_sky.py PRIVATE_SKY_OUTPUT ORIGINAL_STREAM SOURCE_WSM
The full source stream and generated asset bytes stay outside the repository.
"""
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import zlib

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT/'tools'))
from decode_world import decode_model


def verify(output, stream, wsm):
    report = json.loads((output/'scene.json').read_text())
    # The source record extent is carried by WSM rather than guessed from the
    # next chunk. The original source itself supplies every compared corner.
    raw_wsm = wsm.read_bytes()
    offset, size = struct.unpack_from('<2I', raw_wsm, 220)
    with stream.open('rb') as f:
        f.seek(offset);raw = bytes(offset % 32)+f.read(size)
    source = decode_model(raw, offset % 32, len(raw), allow_triangle_statistic_mismatch=True)
    assert source['hash'] == 'be43edbb' and len(source['faces']) == 176
    count = 0
    for name in ('sky-blue', 'sky-clouds'):
        mesh = (output/(name+'.nfm')).read_bytes()
        origin = (output/(name+'.origin')).read_bytes()
        magic, version, crc, half, cx, cy, cz, check = struct.unpack('<4sIIf3fI', origin)
        assert magic == b'NVO1' and version == 1 and crc == struct.unpack_from('<I', mesh, 24)[0]
        assert check == zlib.crc32(origin[:28])
        nv, nb, nt = struct.unpack_from('<3I', mesh, 8)
        assert (nv, nb, nt) == (528, 15, 2)
        textures = [struct.unpack_from('<I', mesh, 32+i*16)[0] for i in range(nt)]
        materials = []
        for i in range(nb):
            first, amount, tex, reserved = struct.unpack_from('<4I', mesh, 32+nt*16+i*16)
            assert not reserved and first == len(materials)
            materials.extend([f'{textures[tex]:08x}']*amount)
        begin = 32+(nb+nt)*16
        for face_index, face in enumerate(source['faces']):
            source_key = face['texture']
            wanted_key = 'f43b323a' if name == 'sky-blue' and source_key == '94d70856' else source_key
            for corner_index, (pi, ci, ui) in enumerate(face['corners']):
                index = face_index*3+corner_index
                v = struct.unpack_from('<12f', mesh, begin+index*48)
                x, y, z = source['positions'][pi]
                expected = (x, z, -y)
                actual = [v[a]*half+center for a, center in enumerate((cx, cy, cz))]
                assert max(abs(a-b) for a,b in zip(actual, expected)) < .0015
                assert v[6:8] == tuple(source['texcoords'][ui])
                color = source['colors'][ci]
                assert max(abs(a-b) for a,b in zip(v[8:11],color[:3])) < 1e-7
                assert v[11] == 1 and materials[index] == wanted_key
                count += 1
    with tempfile.TemporaryDirectory(prefix='nfsmw-sky-reader-') as tmp:
        binary = Path(tmp)/'test'
        subprocess.run(['cc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror',
            '-fsanitize=address,undefined','-I'+str(ROOT/'include'),str(ROOT/'source_bmw/nfs_scene.c'),
            str(ROOT/'tests/test_original_sky.c'),'-lm','-o',str(binary)],check=True)
        subprocess.run([str(binary),str(output/'sky-blue.nfm'),str(output/'sky-clouds.nfm')],check=True)
    result = dict(original_corner_comparisons=count, position_max_tolerance_m=.0015,
        exact_uvs=True, original_rgb_tolerance=1e-7, ordered_materials=True,
        native_reader_sanitizers=True, native_texture_bytes_compared=sum(r['gpu_bytes'] for r in report['native_textures']))
    (output/'verification.json').write_text(json.dumps(result, indent=2)+'\n')
    return result


if __name__ == '__main__':
    print(json.dumps(verify(Path(sys.argv[1]),Path(sys.argv[2]),Path(sys.argv[3])),indent=2))
