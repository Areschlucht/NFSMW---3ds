#!/usr/bin/env python3
"""Compare native plain FEng text quads with the unpatched original producer.

Original text/layout/glyph/kerning functions execute unchanged. Capture hooks
replace only color conversion and renderer submission/transform side effects;
they do not supply widths, positions, glyphs or layout decisions.
"""
import argparse
import ctypes
import hashlib
import json
from pathlib import Path
import random
import struct
import subprocess
import tempfile
from build_feng_fonts import extract
from verify_feng_fonts import Font,FontReference,DOL_SHA
from unicorn import UC_HOOK_CODE,ppc_const as r

class Request(ctypes.Structure):
    _fields_=[('text',ctypes.POINTER(ctypes.c_uint16)),('length',ctypes.c_size_t),
              ('object_flags',ctypes.c_uint32),('format',ctypes.c_uint32),('max_width',ctypes.c_uint32),
              ('leading',ctypes.c_int32),('source_string_address_low16',ctypes.c_uint16)]
class Quad(ctypes.Structure):
    _fields_=[('source_index',ctypes.c_uint32),('unicode',ctypes.c_uint16),
              *[(k,ctypes.c_float) for k in ('x0','y0','x1','y1','z','u0','v0','u1','v1')]]
class Metrics(ctypes.Structure):
    _fields_=[*[(k,ctypes.c_float) for k in ('first_line_width','text_height','final_x','final_y')],
              *[(k,ctypes.c_uint32) for k in ('quad_count','missing_glyphs','line_count')]]
EMIT=ctypes.CFUNCTYPE(ctypes.c_bool,ctypes.c_void_p,ctypes.POINTER(Quad))

class TextReference(FontReference):
    def __init__(self,raw):
        super().__init__(raw)
        self.extra_allowed+=((0x8016e460,0x8016f188),(0x8016a828,0x8016a82c),
                            (0x80167dec,0x80167df0),(0x80167f10,0x80167f14),(0x80168838,0x8016883c))
        self.quads=[]
        def capture(u,address,size,data):
            if address==0x80167f10:
                values=[self.floating(i) for i in range(1,9)]
                values.append(struct.unpack('>f',bytes(u.mem_read(u.reg_read(r.UC_PPC_REG_1)+8,4)))[0])
                self.quads.append(struct.pack('>9f',*values))
            elif address==0x8016a828:u.reg_write(r.UC_PPC_REG_3,0xffffffff)
            elif address not in (0x80167dec,0x80168838):return
            u.reg_write(r.UC_PPC_REG_PC,u.reg_read(r.UC_PPC_REG_LR))
        self.u.hook_add(UC_HOOK_CODE,capture)

    def call(self,address,args):
        u=self.u;u.reg_write(r.UC_PPC_REG_1,0x7000ff00);u.reg_write(r.UC_PPC_REG_LR,0x6000fff0)
        for i,value in enumerate(args):u.reg_write(r.UC_PPC_REG_3+i,value)
        u.emu_start(address,0x6000fff0,count=200000)
        if u.reg_read(r.UC_PPC_REG_PC)!=0x6000fff0:raise ValueError(('Original text reference budget',hex(u.reg_read(r.UC_PPC_REG_PC))))
        return u.reg_read(r.UC_PPC_REG_3)

    def setup_text(self,source,record,text,flags,format,leading,max_width,address):
        self.source(source);u=self.u
        self.feng=0x60005000;self.string=0x60010000+address
        u.mem_write(self.feng,bytes(48))
        u.mem_write(self.feng+8,struct.pack('>II',0x60006000,0x60002000))
        u.mem_write(self.feng+36,struct.pack('>3f',record['height_state'],0,1))
        u.mem_write(0x60006000,bytes(128))
        u.mem_write(0x60006044,struct.pack('>2H',record['atlas']['width'],record['atlas']['height']))
        u.mem_write(0x60007000,bytes(128))
        u.mem_write(0x6000701c,struct.pack('>I',flags))
        u.mem_write(0x6000706c,struct.pack('>IiI',format,leading,max_width))
        u.mem_write(self.string-2,bytes(2))
        u.mem_write(self.string,struct.pack('>'+str(len(text)+1)+'H',*text,0))

    def metrics(self,flags,format,leading,max_width):
        self.call(0x8016ec98,(self.feng,self.string,flags,max_width,int(bool(format&16))))
        width=self.floating(1)
        self.call(0x8016eec0,(self.feng,self.string,leading,flags,max_width,int(bool(format&16))))
        return struct.pack('>2f',width,self.floating(1))

    def render(self):
        self.quads=[]
        self.call(0x8016e460,(self.feng,0x60009000,self.string,0x60007000,0x6000a000,0x6000b000,0x6000c000,0))
        return self.quads

def source_fonts(globala,frontvm):
    from nfs_tpk import chunks
    result={}
    for path in (globala,frontvm):
        raw=path.read_bytes()
        for kind,start,end in chunks(raw,0,len(raw)):
            if kind==0x30201:
                payload=raw[start+8:end];name=payload[:256].split(b'\0')[0].decode('ascii');result[name]=payload[512:]
    return result

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--globala',type=Path,required=True);p.add_argument('--frontvm',type=Path,required=True)
    p.add_argument('--resources',type=Path,required=True);p.add_argument('--dol',type=Path,required=True)
    p.add_argument('--output',type=Path);p.add_argument('--random-cases',type=int,default=128)
    a=p.parse_args();fonts=extract(a.globala,a.frontvm,a.resources);sources=source_fonts(a.globala,a.frontvm)
    raw=a.dol.read_bytes()
    if hashlib.sha256(raw).hexdigest()!=DOL_SHA:raise ValueError('Unexpected original DOL')
    ref=TextReference(raw);root=Path(__file__).resolve().parents[1];rng=random.Random(20051115)
    counts={'layout_cases':0,'quads':0,'rejections':0};pointer_evidence=[]
    with tempfile.TemporaryDirectory(prefix='mw-feng-text-') as tmp:
        so=Path(tmp)/'text.so'
        subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-pedantic','-ffp-contract=off','-fno-fast-math',
            '-shared','-fPIC','-I'+str(root/'include'),str(root/'source_bmw/mw_feng_font.c'),str(root/'source_bmw/mw_feng_text.c'),'-lm','-o',str(so)],check=True)
        lib=ctypes.CDLL(str(so));lib.mw_feng_font_open.argtypes=[ctypes.POINTER(Font),ctypes.c_void_p,ctypes.c_size_t];lib.mw_feng_font_open.restype=ctypes.c_bool
        lib.mw_feng_text_layout.argtypes=[ctypes.POINTER(Font),ctypes.POINTER(Request),EMIT,ctypes.c_void_p,ctypes.POINTER(Metrics)];lib.mw_feng_text_layout.restype=ctypes.c_int
        for name,(packed,record) in sorted(fonts.items()):
            buffer=ctypes.create_string_buffer(packed);font=Font();assert lib.mw_feng_font_open(ctypes.byref(font),buffer,len(packed))
            basic=['','Career','Alias: Most Wanted','Need for Speed','Ta','AVATAR','Game Stats','A\nB','A^B','A\rB','\n','\n\n','  A  B  C',
                   'A\n','A\n\nB','This is a very long line of words','The best driver in Rockport','  leading spaces','TRAILING  ',
                   'Trademark \u2122','\u0153','\u00a0A','\u0099']
            cases=[]
            for i,text in enumerate(basic):
                for format in (0,1,2,4,8,5,10,3,12,16,17,21):
                    cases.append((list(text.encode('utf-16-le')),0,format,(-2,0,3)[i%3],(0,40,120)[i%3],(0x1000,82,0xfffe)[i%3]))
            # Convert byte-list placeholders to code units without Python codec ambiguity.
            cases=[(list(struct.unpack('<'+str(len(text)//2)+'H',bytes(text))),*rest) for text,*rest in cases]
            for i in range(a.random_cases):
                text=''.join(rng.choice('ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789  .,-\n^\r') for _ in range(rng.randrange(1,48)))
                cases.append(([ord(c) for c in text],rng.choice((0,0x20,0x200,0x800,0x820)),rng.randrange(32),rng.randrange(-5,6),rng.choice((0,20,45,100,250)),rng.choice((82,83,0x1000,0xfffe))))
            for text,flags,format,leading,max_width,address in cases:
                vector=(ctypes.c_uint16*max(1,len(text)))(*text)
                request=Request(vector,len(text),flags,format,max_width,leading,address);quads=[]
                @EMIT
                def emit(context,q):
                    v=q.contents;quads.append(struct.pack('>9f',*[getattr(v,k) for k in ('x0','y0','x1','y1','z','u0','v0','u1','v1')]));return True
                metrics=Metrics();status=lib.mw_feng_text_layout(ctypes.byref(font),ctypes.byref(request),emit,None,ctypes.byref(metrics));assert status==0
                ref.setup_text(sources[name],record,text,flags,format,leading,max_width,address)
                original_metrics=ref.metrics(flags,format,leading,max_width)
                native_metrics=struct.pack('>2f',metrics.first_line_width,metrics.text_height)
                assert native_metrics==original_metrics,('metrics',name,text,flags,format,leading,max_width,address,struct.unpack('>2f',native_metrics),struct.unpack('>2f',original_metrics))
                original_quads=ref.render()
                assert quads==original_quads,('quads',name,text,flags,format,leading,max_width,address,[(i,struct.unpack('>9f',q)) for i,q in enumerate(quads)],[(i,struct.unpack('>9f',q)) for i,q in enumerate(original_quads)])
                counts['layout_cases']+=1;counts['quads']+=len(quads)
            if name=='font_mw_body':
                for address in (82,0x1000):
                    ref.setup_text(sources[name],record,[84,97],0,1,0,0,address)
                    pointer_evidence.append({'string':'Ta','source_address_low16':address,'first_line_width':struct.unpack('>f',ref.metrics(0,1,0,0)[:4])[0]})
            for text,format in (([36,73,67,79,78,36],0),([0],0),([9],0),([65],32)):
                vector=(ctypes.c_uint16*len(text))(*text);request=Request(vector,len(text),0,format,0,0,0x1000)
                metrics=Metrics();ctypes.memset(ctypes.byref(metrics),0x6a,ctypes.sizeof(metrics));before=bytes(metrics);called=[]
                @EMIT
                def reject_emit(context,q):called.append(1);return True
                status=lib.mw_feng_text_layout(ctypes.byref(font),ctypes.byref(request),reject_emit,None,ctypes.byref(metrics))
                assert status!=0 and not called and bytes(metrics)==before;counts['rejections']+=1
    result={'schema':1,**counts,'mismatches':0,'pointer_dependent_width_evidence':pointer_evidence,
            'limits':'Original numeric RenderString/width/height/glyph/kerning path; renderer side effects and color packing replaced by explicit capture hooks; not GPU, localization, markup or original allocation parity'}
    if a.output:a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps(result))

if __name__=='__main__':main()
