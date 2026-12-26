"""Pack the stock USA HUDS_Custom_00 faces and rotating needle alpha."""
import hashlib
from PIL import Image
from nfs_tpk import parse
from nfs_huff_reference import decode


def build(archive, output):
    with archive.open('rb') as stream:
        stream.seek(270503936)
        raw = stream.read(10624)
    if hashlib.sha256(raw).hexdigest() != '8c7cfbadd8e5d432615241e29441cf935d9368d64ebe72b274ba5c08e422d971':
        raise ValueError('Unexpected USA HUDS_Custom_00 package')
    textures = {t['name']: Image.frombytes('RGBA', (t['width'], t['height']), t['rgba'])
                for t in parse(raw, decode)}
    data = bytearray(b'NGD1')
    for rpm in (7000, 8000, 9000, 10000):
        face = Image.alpha_composite(textures['TACH_FILL_00'], textures[f'{rpm}_LINES_00'])
        data.extend(face.resize((88, 88), Image.Resampling.LANCZOS).tobytes())
    data.extend(textures['TACH_NEEDLE_00'].getchannel('A').tobytes())
    if len(data) != 4 + 4*88*88*4 + 32*128:
        raise ValueError('Unexpected dial dimensions')
    output.write_bytes(data)
