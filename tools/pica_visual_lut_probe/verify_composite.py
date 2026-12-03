#!/usr/bin/env python3
"""Compare sampled-input PICA graph with the source-derived five-stage GC reference.

This does not validate scene copy filtering or complete frame treatment. The
private input packets and GPU dumps stay outside the source repository.
"""
import argparse
import ctypes
import hashlib
import json
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
Byte4 = ctypes.c_ubyte*4


class Constants(ctypes.Structure):
    _fields_ = [('desaturation',Byte4),('tint',Byte4),('glow',Byte4)]


class Texels(ctypes.Structure):
    _fields_ = [('scene',Byte4),('intensity',Byte4),('black_sample',Byte4),('colour_sample',Byte4)]


def rgba(raw, index):
    return tuple(reversed(raw[index*4:index*4+4]))


def verify(directory):
    profiles = (directory/'pica-composite-profiles.bin').read_bytes()
    scene = (directory/'pica-composite-scene.bin').read_bytes()
    intensity = (directory/'pica-composite-intensity.bin').read_bytes()
    assert len(profiles) == 5*524 and len(scene) == len(intensity) == 256*8*4
    result = []
    with tempfile.TemporaryDirectory(prefix='nfsmw-pica-composite-reference-') as tmp:
        library = Path(tmp)/'reference.so'
        subprocess.run(['cc','-shared','-fPIC','-O2','-Wall','-Wextra','-Werror','-ffp-contract=off',
            '-I'+str(ROOT/'include'),str(ROOT/'source_bmw/mw_original_visual_look.c'),'-lm','-o',str(library)],check=True)
        reference = ctypes.CDLL(str(library))
        reference.mw_original_visual_combine.argtypes = [ctypes.POINTER(Constants),ctypes.POINTER(Texels),ctypes.POINTER(ctypes.c_ubyte)]
        reference.mw_original_visual_combine.restype = ctypes.c_bool
        for profile in range(5):
            packet = profiles[profile*524:(profile+1)*524]
            constants = Constants.from_buffer_copy(packet[512:])
            raw = (directory/f'pica-composite-{profile}.bin').read_bytes()
            assert len(raw) == len(scene)
            channel_errors = [[],[],[],[]]
            worst = None
            for index in range(256*8):
                s = rgba(scene,index);q = rgba(intensity,index)
                assert len(set(q)) == 1
                i = q[0]
                inputs = Texels(Byte4(*s),Byte4(*q),Byte4(*([packet[i]]*4)),Byte4(*([packet[256+i]]*4)))
                wanted = Byte4();assert reference.mw_original_visual_combine(ctypes.byref(constants),ctypes.byref(inputs),wanted)
                actual = rgba(raw,index)
                for channel in range(4):
                    error = actual[channel]-wanted[channel];channel_errors[channel].append(error)
                    if worst is None or abs(error)>worst['absolute_error']:
                        worst = dict(pixel=index,channel=channel,absolute_error=abs(error),source=list(wanted),pica=list(actual),scene=list(s),intensity=i)
            result.append(dict(profile=profile,gpu_sha256=hashlib.sha256(raw).hexdigest(),pixels=256*8,
                channel_max_error=[max(map(abs,e)) for e in channel_errors],
                channel_mean_error=[sum(e)/len(e) for e in channel_errors],
                exact_components=sum(e==0 for errors in channel_errors for e in errors),worst=worst))
    return dict(schema=1,scope='Six-stage PICA graph versus five-stage GC sampled-texel reference; native combiner arithmetic can differ',
        original_profiles=5,pixels=5*256*8,components=5*256*8*4,reports=result,
        maximum_error=max(max(r['channel_max_error']) for r in result),
        physical_hardware_checked=False,frame_copy_filter_checked=False)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('dump_directory',type=Path);parser.add_argument('--report',type=Path)
    args = parser.parse_args();report = verify(args.dump_directory);text = json.dumps(report,indent=2)+'\n'
    if args.report:args.report.write_text(text)
    print(text,end='')
