#!/usr/bin/env python3
"""Check actual portrait GPU filtering/conversion/composition against source math.

Direct VRAM framebuffer dumps are untiled using the validated original physical
framebuffer coordinates. Display-transfer layout is not used as a pixel oracle.
"""
import argparse
import ctypes
import json
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
Byte4 = ctypes.c_ubyte*4


class Constants(ctypes.Structure):
    _fields_ = [('desaturation',Byte4),('tint',Byte4),('glow',Byte4)]


def pattern(x,y,c):
    band = x//40
    if band == 0:return 0
    if band == 1:return 255
    if band < 5:return (y*13)&255 if c == band-2 else 0
    return (x*(17,47,97)[c]+y*(43,79,151)[c]+c*29)&255


def physical(raw,width,height):
    assert len(raw) == width*height*4
    morton = (0,1,4,5,16,17,20,21)
    out = bytearray(240*400*4)
    for py in range(400):
        my = height-1-py
        for px in range(240):
            at = (((my//8)*(width//8)+px//8)*64+morton[px&7]+2*morton[my&7])*4
            to = (px*400+py)*4
            out[to:to+4] = raw[at:at+4][::-1]
    return out


def errors(actual,expected,channels=4):
    assert len(actual) == len(expected)
    differences = [[actual[i]-expected[i] for i in range(c,len(actual),channels)] for c in range(channels)]
    return dict(maximum=[max(map(abs,d)) for d in differences],
        mean=[sum(d)/len(d) for d in differences],
        exact=sum(v == 0 for d in differences for v in d),components=len(actual))


def verify(directory):
    scene = physical((directory/'pica-fast-scene.bin.raw').read_bytes(),256,512)
    filtered = physical((directory/'pica-fast-filter.bin.raw').read_bytes(),256,512)
    intensity = physical((directory/'pica-fast-intensity.bin.raw').read_bytes(),256,512)
    output = physical((directory/'pica-fast-output.bin.raw').read_bytes(),240,400)
    for px in range(240):
        for py in range(400):
            at = (px*400+py)*4
            assert tuple(scene[at:at+4]) == (*[pattern(px,py,c) for c in range(3)],255), (px,py,scene[at:at+4])
            assert len(set(intensity[at:at+4])) == 1
    expected_rgb = bytearray(400*240*3)
    actual_rgb = bytearray(400*240*3)
    for px in range(240):
        for py in range(400):
            at = (px*400+py)*4
            for c in range(3):
                previous = scene[((max(0,px-1))*400+py)*4+c]
                current = scene[at+c]
                following = scene[((min(239,px+1))*400+py)*4+c]
                expected_rgb[(px*400+py)*3+c] = (previous*12+current*26+following*12)>>6
                actual_rgb[(px*400+py)*3+c] = filtered[at+c]
    with tempfile.TemporaryDirectory(prefix='nfsmw-pica-fast-reference-') as tmp:
        library = Path(tmp)/'reference.so'
        subprocess.run(['cc','-shared','-fPIC','-O2','-Wall','-Wextra','-Werror','-ffp-contract=off',
            '-I'+str(ROOT/'include'),str(ROOT/'source_bmw/mw_original_visual_look.c'),
            str(ROOT/'source_bmw/mw_original_visual_frame.c'),'-lm','-o',str(library)],check=True)
        lib = ctypes.CDLL(str(library));ptr = ctypes.POINTER(ctypes.c_ubyte);size = ctypes.c_size_t;uint = ctypes.c_uint
        lib.mw_original_visual_intensity_copy.argtypes = [ptr,size,uint,uint,ctypes.c_bool,ctypes.c_bool,ptr,size]
        lib.mw_original_visual_intensity_copy.restype = ctypes.c_bool
        lib.mw_original_visual_frame.argtypes = [ctypes.POINTER(Constants),ptr,size,ptr,size,uint,uint,ptr,ptr,ptr,size]
        lib.mw_original_visual_frame.restype = ctypes.c_bool
        source = (ctypes.c_ubyte*len(scene)).from_buffer(scene)
        expected_i = bytearray(400*240);expected = (ctypes.c_ubyte*len(expected_i)).from_buffer(expected_i)
        assert lib.mw_original_visual_intensity_copy(source,400*4,400,240,False,True,expected,400)
        packet = (directory/'pica-composite-profiles.bin').read_bytes()[:524]
        constants = Constants.from_buffer_copy(packet[512:]);black = (ctypes.c_ubyte*256).from_buffer_copy(packet[:256]);colour = (ctypes.c_ubyte*256).from_buffer_copy(packet[256:512])
        expected_output = bytearray(len(scene));out = (ctypes.c_ubyte*len(scene)).from_buffer(expected_output)
        assert lib.mw_original_visual_frame(ctypes.byref(constants),source,400*4,expected,400,400,240,black,colour,out,400*4)
    return dict(schema=1,scope='Actual PICA GPU-only three-pass default-profile effect versus source AA-disabled rounded-I8 reference',
        pixels=400*240,source_orientation_exact=True,all_intensity_rgba_replicated=True,
        filter_rgb=errors(actual_rgb,expected_rgb,3),intensity=errors(intensity[0::4],expected_i,1),
        complete_effect=errors(output,expected_output),physical_hardware_checked=False,
        cpu_readback_in_runtime=False)


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__);p.add_argument('dump_directory',type=Path);p.add_argument('--report',type=Path)
    args = p.parse_args();report = verify(args.dump_directory);text = json.dumps(report,indent=2)+'\n'
    if args.report:args.report.write_text(text)
    print(text,end='')
