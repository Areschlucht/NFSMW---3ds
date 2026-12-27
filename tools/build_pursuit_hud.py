"""Convert the USA HUD_SingleRace pursuit subtrees into cropped RGBA layers."""
import hashlib
import struct
from PIL import Image, ImageChops
from frontend_fng_layout import parse_package
from nfs_tpk import chunks, parse
from nfs_huff_reference import decode


def body_font(data):
    count, _, offset = struct.unpack_from('<3I', data, 16)
    atlas = Image.frombytes('L', (256, 256), data[offset:offset+65536])
    glyphs = {}
    for i in range(count):
        code, w, h, x, y, left, top, advance = struct.unpack_from('<HBBHHbBH', data, 48+i*12)
        glyphs[chr(code)] = (atlas.crop((x,y,x+w,y+h)), left, top, advance)
    return glyphs


def build(archive, vm, ingame, globala, ui, output):
    bundle = vm.read_bytes()
    raw = next(bundle[s+8:e] for kind,s,e in chunks(bundle,0,len(bundle))
               if kind == 0x30203 and b'HUD_SingleRace.fng' in bundle[s:s+100])
    if hashlib.sha256(raw).hexdigest() != '2fa5a7b5b2d0185c3775beb7733d42c559e4079949b388db0d965336a1e53dca':
        raise ValueError('Unrecognized HUD_SingleRace layout')
    package = parse_package(raw)
    nodes = package['objects']
    parents = {v['guid']:v for v in nodes}
    glyphs = body_font(ui.read_bytes())
    textures = {}
    with archive.open('rb') as f:
        for path,offset,size in [(globala,0,82560),(ingame,133632,67072),
                                 (None,269469696,174464),(None,270731264,53504)]:
            if path:
                bank = path.read_bytes()[offset:offset+size]
            else:
                f.seek(offset)
                bank = f.read(size)
            for item in parse(bank,decode):
                textures[item['name']] = Image.frombytes('RGBA',(item['width'],item['height']),item['rgba'])

    layers = []
    def layer(index, mode, value=None, control=0):
        obj = node = nodes[index]
        # Crop the central 320x128 of the bottom of the 640x480 FEng canvas.
        x,y = 160,-112
        while node:
            state = node['static']
            if state['size'][:2] != [1,1] and node is not obj:
                raise ValueError('Unexpected parent transform')
            x += state['position'][0]
            y += state['position'][1]
            node = parents.get(node['parent_guid'])
        state = obj['static']
        b,g,r,a = state['color_bgra']
        if obj['type']==2:
            text = obj['string_text'] if value is None else str(value)
            mask = Image.new('L',(256,48))
            advance = 0
            for ch in text:
                glyph,left,top,step = glyphs[ch]
                mask.paste(glyph,(advance+left,top))
                advance += step
            sx,sy = state['size'][:2]
            mask = mask.crop(mask.getbbox())
            # Keep source glyphs legible after the 480-to-240 conversion.
            scale = max(1,12/(mask.height*sy))
            mask = mask.resize((round(mask.width*sx*min(1.15,scale)),round(mask.height*sy*scale)),Image.Resampling.LANCZOS)
            if index in (99,100,120):
                y += mask.height/2
            sprite = Image.new('RGBA',mask.size,'white')
            sprite.putalpha(mask)
            x -= sprite.width*obj['string_justification']/2
        else:
            name = package['resources'][obj['resource_index']]['filename'].split('.')[0].upper()
            w,h = state['size'][:2]
            sprite = textures[name].resize((round(abs(w)),round(abs(h))),Image.Resampling.LANCZOS)
            turn = abs(state['rotation_xyzw'][2])>.99
            if (w<0)!=turn:
                sprite = sprite.transpose(Image.Transpose.FLIP_LEFT_RIGHT)
            if (h<0)!=turn:
                sprite = sprite.transpose(Image.Transpose.FLIP_TOP_BOTTOM)
            x -= sprite.width/2
        y -= sprite.height/2
        animation = b''
        if index in (99,100,102,103):
            script = next(s for s in obj['scripts'] if s['id']==0x026ded57)
            track = next(t for t in script['tracks'] if t['field']=='color_bgra')
            base,start,peak,end = track['keys']
            if ([k['time_units'] for k in track['keys']] != [-1,0,100,200] or
                start['value'] != end['value'] or track['interpolation'] != 1):
                raise ValueError('Unexpected pursuit pulse')
            def rgba(bgra):
                b,g,r,a = bgra
                return bytes((r,g,b,a))
            animation = rgba(state['color_bgra'])
            for key in (start,peak):
                animation += rgba([a+b for a,b in zip(base['value'],key['value'])])
            mode |= 128
        else:
            sprite = ImageChops.multiply(sprite,Image.new('RGBA',sprite.size,(r,g,b,a)))
        sprite = sprite.resize((max(1,round(sprite.width/2)),max(1,round(sprite.height/2))),Image.Resampling.LANCZOS)
        x,y = round(x/2),round(y/2)
        assert 0<=x<=160-sprite.width and 0<=y<=64-sprite.height
        layers.append(bytes([mode,control,x,y,*sprite.size])+animation+sprite.tobytes())

    # Draw using the original object order by descending Z. Runtime changes
    # updates visibility, color tracks and clipping of the original images.
    for i in (84,87,92):
        layer(i,3)
    for count in range(5):
        layer(85,3,count,10+count)
    for digit in range(10):
        layer(86,3,digit,20+digit)
        layer(93,3,digit,30+digit)
    # Object 112 backs the backup timer only.
    for i in (98,101,104,117,116,102,103,*range(106,112),99,100):
        layer(i,1,control={117:1,116:2,102:3,103:4,100:6,99:7}.get(i,0))
    for i in (119,121,122,124,125,120):
        layer(i,2,control=5 if i==122 else 0)
    output.write_bytes(b'NPH2'+struct.pack('<I',len(layers))+b''.join(layers))
