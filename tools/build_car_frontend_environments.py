#!/usr/bin/env python3
"""Recover actual FE override choices and convert the four original maps.

Original manager selection and full EnvMapTextureLoadedCallback execute.
Sprintf and the initialized texture-bank lookup are explicit boundary hooks;
the actual original bStringHash and global pointer store execute unchanged.
No original assets or executable bytes belong in source Git.
"""
import argparse
import ctypes as C
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess
import tempfile
from PIL import Image
from gc_texture import cmpr
from nfs_jdlz import decompress
from nfs_tpk import chunks
from perf_tiling import IMAGE,tiled_rgba8
from vehicle_ppc_reference import OriginalPpcReference,DOL_SHA256

ROOT=Path(__file__).resolve().parents[1]
BANK_SHA='519ef3ece5ed45ec28341982770cbb0f2cc254b10b325835f83a60eb193191fa'
ELF_SHA='6ee16d55d92ad1b337a9b655989c32b2976f95e7c64e148cf83f482c613f79f7'
PIXELS={
 '3f9e1600':('CARLOT_CARSELECTENVMAP','54b444f227c65522d7aac9431d7ff8750852fa1f74cf49131477b32c176afa71'),
 '45af4da7':('QRACE_CARSELECTENVMAP','26d1158da4f4d3dacb4d1771c0e4d84d77d733694a2316edc00423dbc045793f'),
 'f17fe458':('CSHOP_CARSELECTENVMAP','2e0ada8637e915724146813c52d5c446cb2354987c0a2c23504cab83963b8dd6'),
 'f71430ed':('CAREER_CARSELECTENVMAP','150499baba3ede4753d554830bb12826d4767e6c21e5286780ee63d4f0c0ef4b')}
def sha(b):return hashlib.sha256(b).hexdigest()

def selected_textures(raw):
    """Filter original compressed table before decompressing unrelated HUFF.

    Retains real package offsets and checks selected original records directly;
    no regenerated package/header or substituted texture names are involved.
    """
    if sha(raw)!=BANK_SHA:raise ValueError('Original DYNTEX bank identity differs')
    result={}
    for kind,start,end in chunks(raw,0,len(raw)):
        if kind!=0xb3300000:continue
        parts={k:(s,e) for k,s,e in chunks(raw,start+8,end)}
        h,he=parts[0xb3310000];d,de=parts[0xb3320000]
        header={k:(s,e) for k,s,e in chunks(raw,h+8,he)}
        pixels={k:(s,e) for k,s,e in chunks(raw,d+8,de)}
        keys,ke=header[0x33310002];table,te=header[0x33310003]
        if (ke-keys-8)%8:raise ValueError('Malformed source key table')
        count=(ke-keys-8)//8
        if te-table-8!=count*24:raise ValueError('Unexpected compressed table stride')
        pixel,pe=pixels[0x33320002];base=(pixel+0x87)&~127
        for i in range(count):
            key,offset,packed,unpacked,_,_=struct.unpack_from('<6I',raw,table+8+i*24)
            name=f'{key:08x}'
            if name not in PIXELS:continue
            if key!=struct.unpack_from('<I',raw,keys+8+i*8)[0] or name in result:raise ValueError('Ambiguous source texture')
            first=start+offset
            if first<base or first+packed>pe or unpacked<184 or unpacked>1024*1024:raise ValueError('Source packet range differs')
            packet=raw[first:first+packed]
            if packet[:4]!=b'JDLZ':raise ValueError('Expected source JDLZ environment texture')
            data=decompress(packet)
            if len(data)!=unpacked:raise ValueError('Original JDLZ length differs')
            entry=unpacked-184;platform=unpacked-60
            texture_name=data[entry+12:entry+36].split(b'\0')[0].decode('ascii')
            if struct.unpack_from('<I',data,entry+36)[0]!=key or texture_name!=PIXELS[name][0]:raise ValueError('Texture source name/key differs')
            image_offset,palette_offset,image_bytes,palette_bytes=struct.unpack_from('<4I',data,entry+48)
            width,height=struct.unpack_from('<2H',data,entry+68)
            fmt=struct.unpack_from('>I',data,platform+56)[0]
            if (width,height,fmt,image_bytes,palette_bytes,data[entry+85],data[entry+86])!=(128,128,14,8192,0,0,0):raise ValueError('Source environment metadata differs')
            local_base=-image_offset;image_start=local_base+image_offset
            if image_start<0 or image_start+image_bytes>entry:raise ValueError('Source image range differs')
            rgba=cmpr(data[image_start:image_start+image_bytes],width,height)
            if sha(rgba)!=PIXELS[name][1]:raise ValueError('Original decoded environment pixels differ')
            result[name]=dict(key=key,name=texture_name,width=width,height=height,rgba=rgba,
                alpha_test_mode=data[entry+85],blend_mode=data[entry+86],native_format=fmt,
                packet_offset=first,packet_bytes=packed,packet_sha256=sha(packet),
                unpacked_sha256=sha(data),rgba_sha256=sha(rgba),
                texture_record_sha256=sha(data[entry:platform]),platform_record_sha256=sha(data[platform:]))
    if set(result)!=set(PIXELS):raise ValueError('Source environment map coverage differs')
    return result

def capture(dol,elf):
    from unicorn import UC_HOOK_CODE
    from unicorn import ppc_const as r
    raw=dol.read_bytes();ref=OriginalPpcReference(raw);u=ref.uc
    if sha(elf.read_bytes())!=ELF_SHA:raise ValueError('Original debug executable identity differs')
    symbols={int(v[0],16):v[2] for line in subprocess.check_output(['nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3 and len(v[0])==8}
    for address,name in ((0x800feae4,'EnvMapTextureLoadedCallback__Fi'),(0x801346e0,'GetGaragePrefixFromType__9FEManager11eGarageType'),(0x80134650,'GetGarageNameFromType__9FEManager'),(0x80062ecc,'bStringHash__FPCc')):
        if symbols.get(address)!=name:raise ValueError('Original source symbol identity differs')
    def string(address):return bytes(u.mem_read(address,128)).split(b'\0')[0].decode('ascii')
    lookup=[];format_calls=[]
    pointers={int(key,16):ref.ENGINE+i*0x100 for i,key in enumerate(sorted(PIXELS))}
    def hook(uc,pc,size,unused):
        if pc==0x8005e4ac:
            dest,fmt,left,right=[uc.reg_read(reg) for reg in (r.UC_PPC_REG_3,r.UC_PPC_REG_4,r.UC_PPC_REG_5,r.UC_PPC_REG_6)]
            if string(fmt)!='%s_%s' or string(right)!='CARSELECTENVMAP':raise ValueError('Original callback format differs')
            text=string(left)+'_'+string(right);format_calls.append(text);uc.mem_write(dest,text.encode()+b'\0')
            uc.reg_write(r.UC_PPC_REG_3,len(text));uc.reg_write(r.UC_PPC_REG_PC,uc.reg_read(r.UC_PPC_REG_LR))
        elif pc==0x800fd4a0:
            key=uc.reg_read(r.UC_PPC_REG_3);a=uc.reg_read(r.UC_PPC_REG_4);b=uc.reg_read(r.UC_PPC_REG_5)
            if a or b:raise ValueError('Original source lookup flags differ')
            lookup.append(key);uc.reg_write(r.UC_PPC_REG_3,pointers.get(key,0));uc.reg_write(r.UC_PPC_REG_PC,uc.reg_read(r.UC_PPC_REG_LR))
    u.hook_add(UC_HOOK_CODE,hook);u.mem_write(0x8041b970,struct.pack('>I',ref.INSTANCE))
    records=[]
    for garage_type in (-2147483648,-1,*range(0,8),2147483647):
        u.mem_write(ref.INSTANCE+0x34,struct.pack('>I',garage_type&0xffffffff))
        ref.allowed=((0x80134650,0x801346e0),);garage_path=string(ref._call(0x80134650,ref.INSTANCE))
        ref.allowed=((0x801346e0,0x8013475c),);prefix=string(ref._call(0x801346e0,ref.INSTANCE,r4=garage_type))
        ref.allowed=((0x800feae4,0x800feb64),(0x80134604,0x80134618),(0x801346e0,0x8013475c),
            (0x8005e4ac,0x8005e4b0),(0x80062ecc,0x80062efc),(0x800fd4a0,0x800fd4a4))
        ref.write_ranges=((0x8041ac48,0x8041ac4c),);lookup.clear();format_calls.clear();ref._call(0x800feae4,0)
        if len(lookup)!=1 or format_calls!=[prefix+'_CARSELECTENVMAP']:raise ValueError('Original callback path differs')
        pointer=struct.unpack('>I',bytes(u.mem_read(0x8041ac48,4)))[0]
        if pointer!=pointers.get(lookup[0],0) or bool(prefix)!=bool(pointer):raise ValueError('Original override store differs')
        records.append(dict(garage_type=garage_type,garage_path=garage_path,prefix=prefix,texture_name=format_calls[0],
            texture_key=f'{lookup[0]:08x}',valid=bool(pointer)))
    return dict(schema=1,dol_sha256=DOL_SHA256,elf_sha256=sha(elf.read_bytes()),records=records,
        original_callback_calls=len(records),original_prefix_function='801346E0..80134758',
        original_callback='800FEAE4..800FEB60',original_hash='80062ECC..80062EF8',
        limits=['Sprintf simple string formatting and initialized texture-bank lookup are explicit boundary hooks',
                'Actual manager/prefix selection, original hash and global override store execute unchanged',
                'This does not prove asynchronous loader lifetime, sampler state, or final rendered pixels'])

def verify_native(report):
    class Binding(C.Structure):
        _fields_=[('garage_type',C.c_uint32),('texture_key',C.c_uint32),('prefix',C.c_char_p),('texture_name',C.c_char_p),('texture_path',C.c_char_p),('garage_path',C.c_char_p)]
    with tempfile.TemporaryDirectory() as td:
        library=Path(td)/'frontend-env.so'
        subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-pedantic','-shared','-fPIC','-I'+str(ROOT/'include'),str(ROOT/'source_bmw/mw_car_frontend_environment.c'),'-o',str(library)],check=True)
        lib=C.CDLL(str(library));fn=lib.mw_car_frontend_environment;fn.argtypes=[C.c_uint32,C.POINTER(Binding)];fn.restype=C.c_bool
        for row in report['records']:
            out=Binding();C.memset(C.byref(out),0xa5,C.sizeof(out));before=bytes(out)
            valid=fn(row['garage_type']&0xffffffff,C.byref(out));assert valid==row['valid']
            if valid:
                assert out.garage_type==row['garage_type'] and out.texture_key==int(row['texture_key'],16)
                for field in ('prefix','texture_name','garage_path'):assert getattr(out,field).decode()==row[field]
                assert out.texture_path.decode()=='car-lighting/frontend-env/'+row['texture_key']+'.t3x'
            else:assert bytes(out)==before
        assert not fn(1,None)
    return dict(original_cases=len(report['records']),native_mismatches=0)

def build(args):
    textures=selected_textures(args.bank.read_bytes());report=capture(args.dol,args.elf)
    report['native_comparison']=verify_native(report)
    args.output.mkdir(parents=True,exist_ok=True);target=args.output/'textures';target.mkdir(exist_ok=True)
    decoded=json.loads((args.decoded/'manifest.json').read_text())
    for key,texture in textures.items():
        matches=[row for row in decoded if row['hash']==key and row['name']==texture['name']]
        if len(matches)!=1:raise ValueError('Independent decoded texture identity differs')
        image=Image.open(args.decoded/matches[0]['png']).convert('RGBA')
        if image.size!=(128,128) or image.tobytes()!=texture['rgba']:raise ValueError('Independent source decode differs')
        image.save(target/(key+'.png'))
    env=os.environ.copy()
    for key in ('DOCKER_HOST','DOCKER_CONTEXT','DOCKER_TLS','DOCKER_TLS_VERIFY','DOCKER_CERT_PATH'):env.pop(key,None)
    command='for key in 3f9e1600 45af4da7 f17fe458 f71430ed; do tex3ds -f rgba8 -z none -r -o /maps/$key.raw /maps/$key.png || exit; tex3ds -f rgba8 -z none -o /maps/$key.t3x /maps/$key.png || exit; done'
    subprocess.run(['docker','--host=unix:///var/run/docker.sock','run','--rm','--network','none','--user',f'{os.getuid()}:{os.getgid()}',
        '--mount',f'type=bind,src={target.resolve()},dst=/maps',IMAGE,'bash','-lc',command],env=env,check=True)
    outputs=[]
    for key,texture in sorted(textures.items()):
        expected=tiled_rgba8(texture['rgba'],128,128);raw=(target/(key+'.raw')).read_bytes();native=(target/(key+'.t3x')).read_bytes()
        if len(raw)!=65540 or raw[0] or int.from_bytes(raw[1:4],'little')!=65536 or raw[4:]!=expected or not native.endswith(raw):raise ValueError('Native texture tiling differs')
        outputs.append(dict({k:v for k,v in texture.items() if k!='rgba'},native_path='textures/'+key+'.t3x',native_sha256=sha(native),gpu_sha256=sha(expected),gpu_bytes_compared=len(expected)))
    report.update(bank_sha256=BANK_SHA,decoded_manifest_sha256=sha((args.decoded/'manifest.json').read_bytes()),sdk_image=IMAGE,textures=outputs,gpu_bytes_compared=sum(t['gpu_bytes_compared'] for t in outputs),all_gpu_bytes_exact=True)
    (args.output/'manifest.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps({k:report[k] for k in ('original_callback_calls','native_comparison','gpu_bytes_compared','all_gpu_bytes_exact')},indent=2))

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    for name in ('dol','elf','bank','decoded','output'):parser.add_argument('--'+name,type=Path,required=True)
    build(parser.parse_args())
