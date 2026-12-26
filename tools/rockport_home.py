"""Build the Rockport HOME Menu banner from the private BMW and bannertool.

Template layout: carstene1ns/3ds-bannertool 734d33be, source/3ds/data.h.
All offsets are relative to the field holding the pointer in little-endian CGFX.
"""
import hashlib
import math
from pathlib import Path
import shutil
import struct
import subprocess

from PIL import Image


def template():
    exe = Path(shutil.which('bannertool')).read_bytes()
    start = exe.find(bytes.fromhex('43474658fffe14000000000580150100'))
    data = exe[start:start+0x1580]
    if hashlib.sha256(data).hexdigest() != '9db98cc31f8fe7451be66bbb88f50b011e517c284113185295e3b414d1911d0e':
        raise ValueError('Expected the 3ds-bannertool 734d33be CGFX template')
    return bytearray(data[:0x14f8])


def scene(research):
    folder = research/'bmw/scene-v0.18-source-normals'
    mesh = (folder/'body.nfm').read_bytes()
    if mesh[:4] != b'NFM1' or struct.unpack_from('<3I', mesh, 8) != (23112, 28, 19):
        raise ValueError('Unexpected BMW scene')
    # Preserve the logo alpha and reverse the dark-on-white asset for a black outline.
    logo = Image.open(research/'ui-dual-screen/original-art/MW_LOGO.png').convert('RGBA')
    logo = logo.crop(logo.getchannel('A').getbbox())
    logo = Image.merge('RGBA', [band.point(lambda x: 255-x) for band in logo.split()[:3]] +
                       [logo.getchannel('A')])
    atlas = Image.new('RGBA', (512,256))
    atlas.paste(logo.resize((252,43),Image.Resampling.LANCZOS),(2,1))
    rects = []
    for i,(key,_,_,flags) in enumerate(struct.iter_unpack('<4I',mesh[32:336])):
        name = f'{key:08x}'
        lamp = {0:'051ae6de',13:'051ae6de',9:'e626da6d',10:'e626da6d',
                5:'ea977c66',18:'ea977c66'}.get(i)
        path = research/'bmw/textures'/(lamp+'.png') if lamp else folder/'textures'/(name+'.png')
        image = Image.open(path).convert('RGBA')
        if not flags & 1 and i not in (5,18):
            image.putalpha(255)
        # Give the vinyl a dedicated half of the atlas. Share left/right lamps.
        if i == 14:
            x,y,w,h = 257,1,254,254
        elif i in (4,16):
            x,y,w,h = (4,16).index(i)*128+1,47,126,94
        elif i == 17:
            x,y,w,h = 1,143,112,112
        elif i in (9,10,0,13):
            x,y,w,h = 115,143 if i in (9,10) else 189,92,44
        else:
            x,y,w,h = 209+i%2*23,143+i//2*11,21,9
        atlas.paste(image.resize((w,h),Image.Resampling.LANCZOS),(x,y))
        rects.append((x,y,w,h))

    # The logo uses the stock unskinned draw. Only the BMW follows the root bone.
    verts = [(-12,2.1,0,2.5/512,1-43.5/256),(12,2.1,0,253.5/512,1-43.5/256),
             (-12,6.2,0,2.5/512,1-1.5/256),(12,6.2,0,253.5/512,1-1.5/256)]
    indices = []
    lookup = {}
    for first,count,tex,_ in struct.iter_unpack('<4I',mesh[336:784]):
        # Keep the source black glass as an opaque shell in this single-pass banner.
        x,y,w,h = rects[tex]
        for j in range(first,first+count):
            a,b,c,_,_,_,u,v = struct.unpack_from('<8f',mesh,784+j*32)
            pos = (a*8.6,b*8.6-2.1,c*8.6,(x+.5+min(1,max(0,u))*(w-1))/512,
                   1-(y+.5+min(1,max(0,v))*(h-1))/256)
            if pos not in lookup:
                lookup[pos] = len(verts)
                verts.append(pos)
            indices.append(lookup[pos])
    return atlas,verts,indices


def encode(research):
    atlas,verts,indices = scene(research)
    data = template()

    def write(at,fmt,*args):
        struct.pack_into('<'+fmt,data,at,*args)

    def ptr(at,target):
        write(at,'i',target-at)

    def reserve(size):
        at = len(data)
        data.extend(bytes(size))
        return at

    def dictionary(at,name,obj,bit):
        write(at,'4sIIIHHIIIHH',b'DICT',44,1,0xffffffff,1,0,0,0,bit,1,0)
        ptr(at+36,name)
        ptr(at+40,obj)

    # Top-level skeletal animation dictionary and a single transform track.
    table = reserve(44)
    anim = reserve(36)
    tracks = reserve(44)
    elem = reserve(60)
    curve = reserve(44 + 5*8)
    common,bone = 0x1068,0x10b9
    write(0x64,'I',1)
    ptr(0x68,table)
    dictionary(table,common,anim,46)
    write(anim,'4sI',b'CANM',0x05000000)
    ptr(anim+8,common)
    ptr(anim+12,0x1077)
    frames = 360.
    write(anim+16,'IfI',1,frames,1)
    ptr(anim+28,tracks)
    dictionary(tracks,bone,elem,46)
    # Constant scale, pitch and translation. Only Y varies, one turn per loop.
    write(elem,'I',0x400000 | 0xebe0 | 0xc)
    ptr(elem+4,bone)
    ptr(elem+8,bone)
    write(elem+16,'I10f',5,1,1,1,0,0,0,0,0,0,0)
    ptr(elem+36,curve)
    write(curve,'ff4BIII',0,frames,0,0,0,0,4,1,4)
    # Quarter-turn keys avoid equivalent start/end orientations collapsing
    # to a stationary pose when interpolating rotations.
    write(curve+24,'ffIIf',0,frames,196,5,1/frames)
    for k in range(5):
        write(curve+44+k*8,'ff',frames*k/4,-2.25+math.tau*k/4)
    # The stock flat banner declares a zero rotation. Retain the local/world
    # matrix calculation bits and allow the root to rotate.
    write(0xf30,'I',0x1dc & ~4)
    # Enable depth writes as well as testing for overlapping body panels.
    write(0x9d0,'I',3)
    # Draw both windings (some BMW panels use reversed triangles).
    write(0x9c8,'I',0)
    write(0x9c0,'I',3)

    # Reuse the stock face descriptor layout with 16-bit indices for the car.
    sub = reserve(0x60)
    data[sub:sub+0x60] = data[0xdd4:0xe34]
    # Keep rigid and unskinned geometry in separate shapes. Copy just the
    # descriptor headers and rebase their relative references explicitly.
    mesh,shape = reserve(0x80),reserve(0x44)
    data[mesh:mesh+0x80] = data[0x838:0x8b8]
    data[shape:shape+0x44] = data[0xd48:0xd8c]
    meshes,shapes,face = reserve(8),reserve(8),reserve(4)
    for field,listing,logo,car in ((0x1a0,meshes,0x838,mesh),(0x1b0,shapes,0xd48,shape)):
        write(field,'I',2)
        ptr(field+4,listing)
        ptr(listing,logo)
        ptr(listing+4,car)
    ptr(mesh+12,0x14a4)
    write(mesh+24,'I',1)
    ptr(mesh+32,0xec)
    ptr(mesh+112,0x14a4)
    ptr(shape+12,0x14a4)
    ptr(shape+28,0xd94)
    ptr(shape+48,face)
    ptr(face,sub)
    ptr(shape+60,0xd90)
    write(sub+8,'I',1)
    write(sub+0x34,'H',0x1403)
    write(sub+0x3c,'I',len(indices)*2)
    write(0xdc8,'3f',26,15,20)
    reserve((-len(data)-8)%128)
    imag = reserve(8)
    data[imag:imag+4] = b'IMAG'
    write(0x18,'I',imag-0x14)
    ptr(0xe14,len(data))
    data.extend(bytes([0,1,2,1,3,2,0,0]))
    reserve(-len(data)%128)
    ptr(sub+0x40,len(data))
    data.extend(struct.pack(f'<{len(indices)}H',*indices))
    reserve(-len(data)%128)
    write(0xe48,'I',20*len(verts))
    ptr(0xe4c,len(data))
    for v in verts:
        data.extend(struct.pack('<5f',*v))
    reserve(-len(data)%128)
    ptr(0x1054,len(data))
    write(0x1024,'II',256,512)
    write(0x1048,'III',256,512,512*256*2)
    tex = reserve(512*256*2)
    for y in range(256):
        for x in range(512):
            r,g,b,a = atlas.getpixel((x,y))
            m = (x&1)|((y&1)<<1)|((x&2)<<1)|((y&2)<<2)|((x&4)<<2)|((y&4)<<3)
            write(tex+2*((y//8*64+x//8)*64+m),'H',(r>>4)<<12|(g>>4)<<8|(b>>4)<<4|(a>>4))
    write(imag+4,'I',len(data)-imag)
    write(12,'I',len(data))
    return data


def build(research,icon,audio,output):
    output.mkdir(exist_ok=True,parents=True)
    with Image.open(icon) as source:
        if source.width != source.height:
            raise ValueError('Expected a square HOME icon')
        source.convert('RGBA').resize((48,48),Image.Resampling.LANCZOS).save(output/'icon.png')
    (output/'banner.cgfx').write_bytes(encode(research))
    subprocess.run(['bannertool','makesmdh','-s','NFS Most Wanted','-l','Need for Speed Most Wanted',
                    '-p','NFSMW 3DS','-i',output/'icon.png','-o',output/'icon.icn'],check=True)
    subprocess.run(['bannertool','makebanner','-ci',output/'banner.cgfx','-a',audio,
                    '-o',output/'banner.bnr'],check=True)
    from check_rockport_home import check, unpack_banner
    packed = unpack_banner((output/'banner.bnr').read_bytes())
    if packed != (output/'banner.cgfx').read_bytes():
        raise ValueError('HOME banner differs after compression')
    check(packed)
