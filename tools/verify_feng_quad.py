#!/usr/bin/env python3
"""Verify native original FEng image geometry, traversal and numeric ordering.

Original image methods and numeric callees execute unmodified. Texture lookup
and allocation are explicit caller-owned providers; GPU submission is outside
this comparison. Original executable/assets stay private.
"""
import argparse
import ctypes as C
import hashlib
import json
from pathlib import Path
import random
import struct
import subprocess
import tempfile

from build_frontend_scene import HASHES
from frontend_fng_layout import parse_package
from map_recovery_contact_reference import OriginalContactReference
from verify_feng_transform import Data,be
from unicorn import UC_HOOK_CODE,ppc_const as R


class Image(C.Structure):
    _fields_=[('object',Data),('upper_left',C.c_float*2),('lower_right',C.c_float*2)]


class Vertex(C.Structure):
    _fields_=[(x,C.c_float) for x in ('x','y','z','u','v')]+[('color',C.c_uint32)]


class Quad(C.Structure):
    _fields_=[('vertices',Vertex*4),('flags',C.c_uint32),('scale',C.c_uint32)]


class Reference(OriginalContactReference):
    def __init__(self,raw):
        super().__init__(raw,None)
        self.extra_allowed=((0x8016b218,0x8016b748),(0x8016a8ac,0x8016aba8),
                            (0x8016a828,0x8016a8ac),(0x80167dec,0x80167e14),
                            (0x80167f10,0x801680d0),(0x80168390,0x80168838),
                            (0x801688f0,0x80168960),(0x800fed68,0x800fee0c),
                            (0x80329e28,0x80329fa4),(0x80081770,0x80081830),
                            (0x8005e024,0x8005e090),(0x8005e0c8,0x8005e168),
                            (0x8010ab28,0x8010ac40),
                            (0x8018fec8,0x8018fef0),(0x801873d4,0x80187698),
                            (0x80184a10,0x80184e24),(0x8013edf4,0x8013ee14),
                            (0x8013ee80,0x8013eee0),
                            (0x801889fc,0x80188a3c),(0x803147c0,0x80314864),
                            (0x80314950,0x803149e4),(0x8019039c,0x801904d8),
                            (0x8010bb00,0x8010bcc0),(0x801064fc,0x801065b4),
                            (0x80106630,0x80106870),(0x80101224,0x801017a8),
                            (0x80132e40,0x80132ea0),(0x80130bb8,0x80130c2c),
                            (0x8018574c,0x8018577c),(0x801858e4,0x8018590c))
        self.depth=None;self.capture_tev=False;self.tev=[]
        self.capture_render_order=False;self.render_order=[]
        self.capture_blend=False;self.blend_calls=[];self.capture_frontend=False
        self.u.reg_write(R.UC_PPC_REG_2,0x80516dc0)
        self.u.reg_write(R.UC_PPC_REG_13,0x80506dc0)

    def _hook(self,u,address,size,unused):
        if address==0x800fd4a0:  # Source metadata provider, not emulated lookup.
            u.reg_write(R.UC_PPC_REG_3,0x60007500)
        elif address==0x80167e14:  # Allocation only; original constructor runs.
            u.reg_write(R.UC_PPC_REG_3,0x60008000)
        elif address==0x80168838:  # Original quad assembled; GPU submission excluded.
            pass
        elif self.capture_render_order and address==0x6000ff00:
            # Caller-owned FEGameInterface virtual callback captures order only.
            self.render_order.append(u.reg_read(R.UC_PPC_REG_4))
        elif self.capture_frontend and address in (0x8026bf68,0x8010daac,0x8010cf88):
            # GPU texture binding, screen vertex-format setup and unlit channel
            # setup do not alter blend/alpha state; submission is excluded.
            if address==0x8010daac:u.reg_write(R.UC_PPC_REG_3,0)
        elif self.capture_blend and address in (0x8034043c,0x803404e8,0x8034051c,0x8033fe70,0x8010895c):
            self.blend_calls.append((address,[u.reg_read(R.UC_PPC_REG_0+i) for i in range(3,8)]))
        elif self.capture_tev and address in (0x8033e424,0x8033e460,0x803400dc,
                0x8033ca38,0x8033c7b8,0x8033ff40,0x8033fb34,0x8033fbbc,
                0x8033fb78,0x8033fc24):
            self.tev.append((address,[u.reg_read(R.UC_PPC_REG_0+i) for i in range(3,10)]))
        else:
            if address==0x80187638:
                self.depth=bytes(u.mem_read(u.reg_read(R.UC_PPC_REG_1)+0x20,4))
            return super()._hook(u,address,size,unused)
        u.reg_write(R.UC_PPC_REG_PC,u.reg_read(R.UC_PPC_REG_LR))

    def call(self,address,end=0x6000fff0):
        self.u.reg_write(R.UC_PPC_REG_1,0x7000f000)
        self.u.reg_write(R.UC_PPC_REG_LR,0x6000fff0)
        self.u.emu_start(address,end,count=1000000)
        if self.u.reg_read(R.UC_PPC_REG_PC)!=end:raise ValueError('Original quad instruction budget')

    def image(self,image,kind,colors,width,height,parent,pc):
        u=self.u
        raw=be(image.object)+struct.pack('>4f',*image.upper_left,*image.lower_right)
        if kind==9:raw+=struct.pack('>16i',*[x for row in colors for x in row])
        u.mem_write(0x60000000,raw)
        obj=bytearray(96);struct.pack_into('>I',obj,0x18,kind)
        struct.pack_into('>H',obj,0x20,int(parent is not None))
        struct.pack_into('>I',obj,0x2c,0x60000000);u.mem_write(0x60000100,bytes(obj))
        context=bytearray(160);context[:64]=struct.pack('>16f',*(parent or [0]*16))
        context[156:160]=bytes([pc[3],pc[2],pc[1],pc[0]])
        u.mem_write(0x600040a4,bytes(context))
        cached=bytearray(100);struct.pack_into('>II',cached,0x18,0x60007018,0x60007018)
        u.mem_write(0x60007000,bytes(cached));texture=bytearray(128)
        struct.pack_into('>hh',texture,0x44,width,height);u.mem_write(0x60007500,bytes(texture))
        u.mem_write(0x60008000,bytes(164))
        for reg,value in ((3,0x60004000),(4,0x60000100),(5,0x60007000),(6,0)):
            u.reg_write(R.UC_PPC_REG_0+reg,value)
        self.call(0x8016b218 if kind==1 else 0x8016b470)
        poly=bytes(u.mem_read(0x60008008,148));output=[]
        for i in range(4):
            output.extend(struct.unpack_from('>3f',poly,i*16))
            output.extend(struct.unpack_from('>2f',poly,64+i*8))
            output.append(struct.unpack_from('>I',poly,128+i*4)[0])
        return b''.join(struct.pack('>5fI',*output[i*6:i*6+6]) for i in range(4))+struct.pack('>II',poly[144],2)

    def group(self,data,parent,view):
        u=self.u;u.mem_write(0x60000000,be(data))
        u.mem_write(0x60001000,struct.pack('>16f',*parent))
        u.mem_write(0x60001100,struct.pack('>16f',*view))
        for reg,value in ((31,0x60000000),(25,0x60001000),(26,0x60001100)):
            u.reg_write(R.UC_PPC_REG_0+reg,value)
        self.call(0x80187440,0x80187500)
        return bytes(u.mem_read(0x7000f048,128))

    def rect(self,transform,scalars,colors):
        u=self.u;screen=[1 if i%5==0 else 0 for i in range(16)];screen[12:14]=[320,240]
        u.mem_write(0x60001000,struct.pack('>16f',*transform))
        u.mem_write(0x60001200,struct.pack('>16f',*screen))
        for reg,value in ((3,0x60001100),(4,0x60001200),(5,0x60001000)):
            u.reg_write(R.UC_PPC_REG_0+reg,value)
        self.call(0x8005e024)
        cached=bytearray(100);struct.pack_into('>II',cached,0x18,0x60007018,0x60007018)
        cached[0x24:0x64]=bytes(u.mem_read(0x60001100,64))
        u.mem_write(0x60007000,bytes(cached));u.mem_write(0x60008000,bytes(164))
        u.mem_write(0x60001300,struct.pack('>4I',*colors));u.mem_write(0x7000f008,struct.pack('>f',scalars[8]))
        for i,value in enumerate(scalars[:8]):self.putfloating(i+1,value)
        for reg,value in ((3,0x60007000),(4,0x60001300),(5,0)):
            u.reg_write(R.UC_PPC_REG_0+reg,value)
        self.call(0x80167f10)
        poly=bytes(u.mem_read(0x60008008,148))
        return b''.join(struct.pack('>5fI',*struct.unpack_from('>3f',poly,i*16),
                                   *struct.unpack_from('>2f',poly,64+i*8),
                                   struct.unpack_from('>I',poly,128+i*4)[0]) for i in range(4))+struct.pack('>II',poly[144],2)

    def sort_depth(self,data,view):
        u=self.u;u.mem_write(0x60000000,be(data));obj=bytearray(96)
        struct.pack_into('>I',obj,0x2c,0x60000000);u.mem_write(0x60000100,bytes(obj))
        u.mem_write(0x60001000,struct.pack('>16f',*view));u.mem_write(0x6000411c,bytes(4))
        for reg,value in ((3,0x60004000),(4,0x60000100),(5,0x60001000),(6,1)):
            u.reg_write(R.UC_PPC_REG_0+reg,value)
        self.depth=None;self.call(0x801875a0)
        return self.depth

    def sorted_objects(self,depths):
        u=self.u;packet=bytearray(0x4004);struct.pack_into('>I',packet,0,len(depths))
        for i,z in enumerate(depths):struct.pack_into('>If',packet,4+i*8,i+1,z)
        u.mem_write(0x60000000,bytes(packet));u.reg_write(R.UC_PPC_REG_3,0x60000000)
        self.call(0x8019039c)
        return [struct.unpack('>I',bytes(u.mem_read(0x60000004+i*8,4)))[0] for i in range(len(depths))]

    def consume_sorted(self,objects):
        u=self.u;packet=bytearray(len(objects)*8)
        for i,obj in enumerate(objects):struct.pack_into('>II',packet,i*8,obj,0)
        if packet:u.mem_write(0x60000000,bytes(packet))
        u.mem_write(0x60005000,struct.pack('>I',0x60005100))
        vtable=bytearray(0x78);struct.pack_into('>I',vtable,0x74,0x6000ff00)
        u.mem_write(0x60005100,bytes(vtable));u.mem_write(0x6000ff00,b'\x4e\x80\x00\x20')
        for reg,value in ((3,0x60005000),(4,0x60000000),(5,len(objects))):
            u.reg_write(R.UC_PPC_REG_0+reg,value)
        self.capture_render_order=True;self.render_order=[]
        try:self.call(0x8013ee80)
        finally:self.capture_render_order=False
        return list(self.render_order)

    def blend_state(self,blend,usage,opt=0,frontend=False):
        u=self.u;texture=bytearray(128);texture[0x55]=usage;texture[0x56]=blend
        u.mem_write(0x60007500,bytes(texture))
        cache=bytearray([255]*20);cache[6]=40;u.mem_write(0x8041afac,bytes(cache))
        self.capture_blend=True;self.blend_calls=[];self.capture_frontend=frontend
        self.capture_tev=frontend
        try:
            if frontend:
                u.mem_write(0x60004000,bytes(0x100));u.mem_write(0x60008000,bytes(0x100))
                u.mem_write(0x8041b408,struct.pack('>II',1,0))
                for reg,value in ((3,0x60004000),(4,0x60008000),(5,0x60007500),(6,0)):
                    u.reg_write(R.UC_PPC_REG_0+reg,value)
                self.call(0x80101224,0x801016b4)
            else:
                u.reg_write(R.UC_PPC_REG_3,0x60007500);u.reg_write(R.UC_PPC_REG_4,opt)
                self.call(0x801066d8)
        finally:
            self.capture_blend=False;self.capture_frontend=False;self.capture_tev=False
        return list(self.blend_calls)

    def hide_pc_tree(self,flags):
        u=self.u;addresses=[0x60006000+i*0x100 for i in range(4)]
        types=[5,2,5,1]
        for i,address in enumerate(addresses):
            node=bytearray(100);struct.pack_into('>II',node,0x18,types[i],flags[i])
            if i==0:struct.pack_into('>II',node,0x5c,2,addresses[1])
            if i==1:struct.pack_into('>I',node,0,addresses[2])
            if i==2:struct.pack_into('>II',node,0x5c,1,addresses[3])
            u.mem_write(address,bytes(node))
        u.reg_write(R.UC_PPC_REG_3,0x60005000);u.reg_write(R.UC_PPC_REG_4,addresses[0])
        self.call(0x80132e40)
        return [struct.unpack('>I',bytes(u.mem_read(address+0x1c,4)))[0] for address in addresses]


def native_bytes(quad):
    return b''.join(struct.pack('>5fI',v.x,v.y,v.z,v.u,v.v,v.color) for v in quad.vertices)+struct.pack('>II',quad.flags,quad.scale)


def verify(args):
    raw=args.dol.read_bytes()
    if hashlib.sha256(raw).hexdigest()!=HASHES['dol']:raise ValueError('Wrong original executable')
    ref=Reference(raw);rng=random.Random(0x8016b218);root=Path(__file__).resolve().parents[1]
    rows=[];seen=set()
    if args.fng_directory:
        for path in sorted(args.fng_directory.glob('*.fng')):
            source=path.read_bytes();sha=hashlib.sha256(source).hexdigest()
            if sha in seen:continue
            seen.add(sha)
            for obj in parse_package(source)['objects']:
                if obj['type'] not in (1,9):continue
                data=bytes.fromhex(obj['static']['raw_hex'])
                image=Image.from_buffer_copy(data[:84]);colors=None
                if obj['type']==9:colors=struct.unpack_from('<16i',data,84)
                if image.object.color[3]!=0:
                    rows.append((path.name+':'+hex(obj['guid']),obj['type'],image,colors))
                if len(rows)>=args.authored_limit:break
            if len(rows)>=args.authored_limit:break
    authored=len(rows)
    for i in range(args.cases):
        image=Image();d=image.object;d.color[:]=[rng.randrange(-255,511) for _ in range(4)]
        if d.color[3]==0:d.color[3]=255
        d.pivot[:]=[rng.uniform(-200,200) for _ in range(3)];d.position[:]=[rng.uniform(-500,500) for _ in range(3)]
        d.rotation[:]=[rng.uniform(-1,1) for _ in range(4)];d.size[:]=[rng.uniform(-200,200) for _ in range(3)]
        image.upper_left[:]=[rng.uniform(-1,1) for _ in range(2)]
        image.lower_right[:]=[rng.uniform(0,2) for _ in range(2)]
        rows.append(('synthetic'+str(i),9 if i%2 else 1,image,[rng.randrange(-255,511) for _ in range(16)]))
    with tempfile.TemporaryDirectory(prefix='mw-feng-quad-') as name:
        so=Path(name)/'quad.so'
        subprocess.run(['cc','-shared','-fPIC','-O2','-fno-fast-math','-ffp-contract=off','-Wall','-Wextra','-Werror',
                        '-I'+str(root/'include'),str(root/'source_bmw/mw_feng_quad.c'),
                        str(root/'source_bmw/mw_feng_transform.c'),'-lm','-o',str(so)],check=True)
        lib=C.CDLL(str(so));matrix=C.c_float*16;color=C.c_int32*4;pc_type=C.c_uint8*4;colors_type=(C.c_int32*4)*4
        lib.mw_feng_transform.argtypes=[C.POINTER(Data),C.c_float,C.POINTER(C.c_float),C.POINTER(C.c_uint8),C.POINTER(C.c_float),C.POINTER(C.c_int32)]
        lib.mw_feng_transform.restype=C.c_bool
        lib.mw_feng_quad_make.argtypes=[C.c_uint32,C.c_uint32,C.POINTER(Image),C.POINTER(C.c_int32*4),C.POINTER(C.c_float),C.POINTER(C.c_int32),C.c_uint32,C.c_uint32,C.c_uint32,C.POINTER(Quad)]
        lib.mw_feng_quad_make.restype=C.c_int
        lib.mw_feng_quad_group_traversal.argtypes=[C.POINTER(Data),C.POINTER(C.c_float),C.POINTER(C.c_float),C.POINTER(C.c_float),C.POINTER(C.c_float)]
        lib.mw_feng_quad_group_traversal.restype=C.c_int
        lib.mw_feng_quad_sort_depth.argtypes=[C.POINTER(Data),C.POINTER(C.c_float),C.POINTER(C.c_float)]
        lib.mw_feng_quad_sort_depth.restype=C.c_int
        lib.mw_feng_quad_rect.argtypes=[C.POINTER(C.c_float)]+[C.c_float]*9+[C.POINTER(C.c_uint32),C.POINTER(Quad)]
        lib.mw_feng_quad_rect.restype=C.c_int
        lib.mw_feng_quad_color.argtypes=[C.POINTER(C.c_int32),C.POINTER(C.c_uint32)]
        lib.mw_feng_quad_color.restype=C.c_bool
        count=0;group_count=0;depth_count=0
        for label,kind,image,rawcolors in rows:
            vertex_colors=colors_type()
            if rawcolors:
                for i,x in enumerate(rawcolors):vertex_colors[i//4][i%4]=x
            for has_parent in (False,True):
                parent=matrix(*[rng.uniform(-2,2) for _ in range(16)])
                pc=pc_type(*[rng.randrange(256) for _ in range(4)])
                trans=matrix();effective=color()
                assert lib.mw_feng_transform(C.byref(image.object),1,parent if has_parent else None,pc if has_parent else None,trans,effective)
                width=rng.choice((1,2,3,7,32,63,128,255,320,640,1024));height=rng.choice((1,3,32,64,127,240,480,512))
                expected=ref.image(image,kind,vertex_colors,width,height,list(parent) if has_parent else None,list(pc))
                actual=Quad();status=lib.mw_feng_quad_make(kind,0,C.byref(image),vertex_colors,trans,effective,width,height,0,C.byref(actual))
                if status!=1 or native_bytes(actual)!=expected:
                    raise AssertionError(('image',label,has_parent,kind,width,height,status,
                                          [(i,native_bytes(actual)[i:i+4].hex(),expected[i:i+4].hex()) for i in range(0,len(expected),4) if native_bytes(actual)[i:i+4]!=expected[i:i+4]]))
                count+=1
                view=matrix(*[rng.uniform(-2,2) for _ in range(16)])
                expected=ref.group(image.object,list(parent),list(view));context=matrix();context_view=matrix()
                assert lib.mw_feng_quad_group_traversal(C.byref(image.object),parent,view,context,context_view)==1
                actual_bytes=struct.pack('>32f',*context,*context_view)
                if actual_bytes!=expected:raise AssertionError(('group',label,[(i,actual_bytes[i:i+4].hex(),expected[i:i+4].hex()) for i in range(0,128,4) if actual_bytes[i:i+4]!=expected[i:i+4]]))
                group_count+=1
                expected=ref.sort_depth(image.object,list(view));depth=C.c_float()
                assert lib.mw_feng_quad_sort_depth(C.byref(image.object),view,C.byref(depth))==1
                if struct.pack('>f',depth.value)!=expected:raise AssertionError(('depth',label,depth.value,expected.hex()))
                depth_count+=1
        rect_count=0;color_count=0
        for i in range(512):
            transform=matrix(*[rng.uniform(-20,20) for _ in range(16)])
            scalars=[C.c_float(rng.uniform(-500,500)).value for _ in range(5)]+[C.c_float(rng.uniform(-2,2)).value for _ in range(4)]
            rgba=(C.c_uint32*4)(*[rng.randrange(1<<32) for _ in range(4)])
            expected=ref.rect(list(transform),scalars,list(rgba));out=Quad()
            assert lib.mw_feng_quad_rect(transform,*scalars,rgba,C.byref(out))==1
            if native_bytes(out)!=expected:raise AssertionError(('rect',i,native_bytes(out).hex(),expected.hex()))
            rect_count+=1
        for i in range(1024):
            bgra=color(*[rng.choice((-2147483648,-32768,-255,-1,0,1,255,32767,2147483647,rng.randrange(-2147483648,2147483648))) for _ in range(4)])
            ref.u.mem_write(0x60000000,struct.pack('>4i',*bgra));ref.u.reg_write(R.UC_PPC_REG_3,0x60000000)
            ref.call(0x8016a828);expected=ref.u.reg_read(R.UC_PPC_REG_3)&0xffffffff;out=C.c_uint32()
            assert lib.mw_feng_quad_color(bgra,C.byref(out))
            if out.value!=expected:raise AssertionError(('color',i,list(bgra),hex(out.value),hex(expected)))
            color_count+=1
        sort_count=0;consumed_count=0
        for count_in in (0,1,2,7,127,512,1024):
            depths=[C.c_float(rng.choice((1,2,3,10,100,rng.uniform(.001,10000)))).value for _ in range(count_in)]
            expected=[i+1 for i in sorted(range(count_in),key=lambda i:depths[i])]
            sorted_objects=ref.sorted_objects(depths)
            if sorted_objects!=expected:raise AssertionError('Original sort order/ties differ')
            if ref.consume_sorted(sorted_objects)!=list(reversed(expected)):
                raise AssertionError('Original render consumption order/ties differ')
            sort_count+=count_in
            consumed_count+=count_in
        ref.capture_tev=True;ref.tev=[];ref.u.mem_write(0x8041b408,struct.pack('>II',1,0));ref.call(0x8010bb00)
        color_ops=[args for address,args in ref.tev if address==0x8033fbbc]
        alpha_ops=[args for address,args in ref.tev if address==0x8033fc24]
        assert [x[:6] for x in color_ops]==[[0,0,0,1,1,1],[1,0,0,0,1,0]]
        assert [x[:6] for x in alpha_ops]==[[0,0,0,1,1,1],[1,0,0,0,1,0]]
        ref.capture_tev=False
        initial_tev_calls=len(ref.tev)
        def assert_blend(calls,blend,usage):
            mode=1 if 1<=blend<=8 else 0
            src=4 if blend<=8 else 1;dst=1 if blend==2 else 5 if blend<=8 else 0
            blend_calls=[p[:4] for a,p in calls if a==0x8034043c]
            alpha_calls=[p for a,p in calls if a==0x8033fe70]
            z_calls=[p[:3] for a,p in calls if a==0x803404e8]
            assert blend_calls==[[mode,src,dst,5]],(blend,usage,blend_calls)
            assert alpha_calls==([[4,40,0,7,0]] if usage==1 else [[7,0,0,7,0]])
            assert z_calls==[[1,3,0 if mode else 1]]
        blend_count=0;frontend_blend_count=0
        for blend in (*range(9),255):
            for usage in (0,1,2):
                for opt in (0,1,255):
                    assert_blend(ref.blend_state(blend,usage,opt),blend,usage);blend_count+=1
        for blend in (0,1,2):
            for usage in (0,1):
                assert_blend(ref.blend_state(blend,usage,frontend=True),blend,usage)
                frontend_blend_count+=1
        pc_tree_cases=0
        for root_flags in (0xc0000008,0xd0000008,0x40000040,0x40000000):
            initial=[root_flags,0x50000000,0x40000000,0x40000000]
            expected=list(initial)
            if root_flags&8:
                expected=[x|0x02400001 for x in expected];expected[0]&=~0x10000000
            assert ref.hide_pc_tree(initial)==expected
            pc_tree_cases+=1
        ref.u.mem_write(0x60004000,bytes(0x5268));ref.u.reg_write(R.UC_PPC_REG_30,0x60004000)
        ref.call(0x8018574c,0x8018577c)
        assert struct.unpack('>I',bytes(ref.u.mem_read(0x60004000,4)))[0]==1
        for executing in (0,1):
            ref.u.mem_write(0x600040ec,bytes(4));ref.u.reg_write(R.UC_PPC_REG_3,0x60004000)
            ref.u.reg_write(R.UC_PPC_REG_4,executing);ref.call(0x801858e4)
            assert struct.unpack('>I',bytes(ref.u.mem_read(0x60004000,4)))[0]==executing
        image=Image();image.object.color[:]=[255]*4;image.object.rotation[3]=1;image.object.size[:]=[1]*3
        identity=matrix(*[1 if i%5==0 else 0 for i in range(16)]);effective=color(255,255,255,255)
        rejected=0
        for kind,flags,width,height,operations,status in ((1,1,32,32,0,2),(1,8,32,32,0,2),
                (12,0,32,32,0,-1),(1,0,32,32,1,-1),(1,0,32,32,2,-1),
                (1,0,0,32,0,0),(1,0,32,0,0,0),(1,0,32768,32,0,0)):
            out=Quad.from_buffer_copy(bytes([0x5a])*C.sizeof(Quad));before=bytes(out)
            assert lib.mw_feng_quad_make(kind,flags,C.byref(image),None,identity,effective,width,height,operations,C.byref(out))==status
            assert bytes(out)==before;rejected+=1
        image.object.color[3]=0
        out=Quad.from_buffer_copy(bytes([0x5a])*C.sizeof(Quad));before=bytes(out)
        assert lib.mw_feng_quad_make(1,0,C.byref(image),None,identity,effective,32,32,0,C.byref(out))==2
        assert bytes(out)==before;rejected+=1
        context=matrix(*range(16));context_view=matrix(*range(16));before=bytes(context)+bytes(context_view)
        assert lib.mw_feng_quad_group_traversal(C.byref(image.object),identity,identity,context,context_view)==2
        assert bytes(context)+bytes(context_view)==before;rejected+=1
        depth=C.c_float(17.25)
        assert lib.mw_feng_quad_sort_depth(C.byref(image.object),identity,C.byref(depth))==2 and depth.value==17.25;rejected+=1
        image.object.color[3]=255
        for target in ('uv','matrix'):
            bad=Image.from_buffer_copy(image);trans=matrix(*identity)
            if target=='uv':bad.upper_left[0]=float('nan')
            else:trans[5]=float('inf')
            out=Quad.from_buffer_copy(bytes([0x5a])*C.sizeof(Quad));before=bytes(out)
            assert lib.mw_feng_quad_make(1,0,C.byref(bad),None,trans,effective,32,32,0,C.byref(out))==0
            assert bytes(out)==before;rejected+=1
    return {'source_sha256':HASHES['dol'],'authored_images':authored,'synthetic_images':args.cases,
            'image_quad_cases':count,'group_traversal_cases':group_count,'sort_depth_cases':depth_count,
            'general_rectangle_cases':rect_count,'color_packing_cases':color_count,
            'original_stable_sorted_objects':sort_count,'original_reverse_consumed_objects':consumed_count,
            'original_tev_calls':initial_tev_calls,
            'original_frontend_default_tev_calls':len(ref.tev)-initial_tev_calls,
            'original_blend_state_cases':blend_count,'original_frontend_default_blend_cases':frontend_blend_count,
            'original_pc_hide_tree_cases':pc_tree_cases,'original_constructor_execution':True,
            'raster_rgb_alpha_scale':2,'invalid_unsupported_hidden_cases':rejected,'bit_mismatches':0,
            'limits':['Texture metadata and allocation are explicit caller-owned providers; archive lookup/heap excluded',
                      'GPU submission/clipping/multitexture and GPU rounding excluded',
                      'Group numeric fragment and full FEngine depth method verified; no complete frontend flow claim']}


def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('dol',type=Path)
    p.add_argument('--fng-directory',type=Path);p.add_argument('--authored-limit',type=int,default=1000)
    p.add_argument('--cases',type=int,default=256);p.add_argument('--output',type=Path);a=p.parse_args()
    if not 1<=a.cases<=10000 or not 1<=a.authored_limit<=100000:p.error('Case limits out of range')
    report=json.dumps(verify(a),indent=2)+'\n'
    if a.output:a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_text(report)
    print(report,end='')


if __name__=='__main__':main()
