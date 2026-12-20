"""Pack the USA GameCube free-roam MINI_MAP chops and HUD mask for RomFS."""
from pathlib import Path
import argparse
import hashlib
import struct
import zlib

from PIL import Image
from frontend_flow_inventory import frontend_jdlz
from nfs_tpk import parse


def build(archive, globalb, ingame, owner):
    with archive.open('rb') as f:
        f.seek(9054208)
        block = f.read(126688)
    if hashlib.sha256(block).hexdigest() != '229bbe44d6202bdb9b478f885ce3a062d3947b389343eb138b3b5f62fcdc8c93':
        raise ValueError('Expected free-roam chunks in ZZDATA1 part02')
    atlas = Image.new('RGB', (512, 1024))
    pos = 0
    for i in range(64):
        tag, size = struct.unpack_from('<II', block, pos)
        packed = struct.unpack_from('<I', block, pos + 20)[0]
        if tag != 0x3a100 or packed > size:
            raise ValueError('Bad minimap chunk')
        payload, _ = frontend_jdlz(block[pos+8:pos+8+packed])
        tile, = parse(payload)
        if (tile['name'], tile['width'], tile['height']) != (f'MINI_MAP_CHOP{i}', 64, 128):
            raise ValueError('Incorrect tile sequence')
        atlas.paste(Image.frombytes('RGBA', (64, 128), tile['rgba']), (64*(i%8), 128*(i//8)))
        pos += size+8
    raw = globalb.read_bytes()
    if hashlib.sha256(raw).hexdigest() != 'da02353de70dea3a8a51d6231e4efde15ab8c5c72eed6119a49bc9dad20b770b':
        raise ValueError('Expected decoded GLOBALB_VM_NGC')
    # TrackInfo for Track_2000, fields AC, B0 and B4.
    calibration = raw[0x3d948+0xac:0x3d948+0xb8]
    hud = {t['hash']:t for t in parse(ingame.read_bytes())}
    mask = hud['40cdc515']
    arrows = bytearray()
    for key in ('ada85247','dac364e9'):
        icon = hud[key]
        if (icon['width'],icon['height']) != (16,16):
            raise ValueError('Invalid vehicle arrow')
        arrows.extend(icon['rgba'])
    if (mask['name'],mask['width'],mask['height']) != ('MINIMAP_MASK',128,128):
        raise ValueError('Invalid HUD mask')
    indexed = atlas.quantize(colors=256, dither=Image.Dither.NONE)
    palette = bytes(indexed.getpalette()).ljust(768,b'\0')
    payload = calibration + mask['rgba'][3::4] + palette + indexed.tobytes() + arrows
    flame = hud['c30ea0a9']
    profile = owner.read_bytes()
    if (flame['name'],flame['width'],flame['height']) != ('HEAT_ICON',16,16):
        raise ValueError('Unexpected heat icon')
    if hashlib.sha256(profile).hexdigest() != '65c4a4a6dd8b7383cf0fe612bd12a299f0803b89faf8bfc15cf4b3eb59e2a9a0':
        raise ValueError('Invalid pursuit profile')
    payload += flame['rgba'] + profile
    return b'NMM2' + struct.pack('<I', zlib.crc32(payload)) + payload


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('archive','globalb','ingame','owner','output'):
        parser.add_argument(name,type=Path)
    args = parser.parse_args()
    args.output.write_bytes(build(args.archive,args.globalb,args.ingame,args.owner))
