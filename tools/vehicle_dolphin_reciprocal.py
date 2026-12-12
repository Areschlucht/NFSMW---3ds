#!/usr/bin/env python3
"""Host-only checksum-pinned Dolphin reciprocal estimate oracle.

External GPL sources are compiled in a temporary directory, never copied into
the native port. This supplies emulator evidence rather than hardware traces.
"""
import ctypes
from pathlib import Path
import hashlib
import shutil
import struct
import subprocess
import tempfile
from vehicle_dolphin_frsqrte import COMMIT,SOURCES


class DolphinReciprocalReference:
    def __init__(self,directory):
        directory=Path(directory)
        for name,expected in SOURCES.items():
            if hashlib.sha256((directory/name).read_bytes()).hexdigest()!=expected:
                raise ValueError('Unexpected Dolphin reference source: '+name)
        self.temporary=tempfile.TemporaryDirectory(prefix='mw-offline-dolphin-reciprocal-')
        root=Path(self.temporary.name);common=root/'Common';common.mkdir()
        for name in SOURCES:shutil.copyfile(directory/name,common/name)
        wrapper=root/'adapter.cpp'
        wrapper.write_text('#include "Common/FloatUtils.h"\nextern "C" double mw_offline_dolphin_reciprocal(double x){return Common::ApproximateReciprocal(x);}\n')
        library=root/'reference.so'
        subprocess.run(['c++','-std=c++20','-O2','-fno-fast-math','-shared','-fPIC','-I'+str(root),str(common/'FloatUtils.cpp'),str(wrapper),'-o',str(library)],check=True)
        self.library=ctypes.CDLL(str(library));self.function=self.library.mw_offline_dolphin_reciprocal
        self.function.argtypes=[ctypes.c_double];self.function.restype=ctypes.c_double

    def estimate(self,value):return self.function(value)
    def estimate_float(self,value):
        result=self.estimate(value)
        try:return struct.unpack('>f',struct.pack('>f',result))[0]
        except OverflowError:return float('-inf') if result<0 else float('inf')
    def close(self):self.temporary.cleanup()
    def __enter__(self):return self
    def __exit__(self,*args):self.close()
