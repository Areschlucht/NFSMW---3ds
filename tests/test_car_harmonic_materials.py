#!/usr/bin/env python3
"""Validate private original material capture/native packet and C admission."""
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
ROOT=Path(__file__).resolve().parents[1]
if __name__=='__main__':
    if len(sys.argv)!=3:raise SystemExit('Usage: test_car_harmonic_materials.py PRIVATE_NHM PRIVATE_CACHE_JSON')
    raw=Path(sys.argv[1]).read_bytes();rows=json.loads(Path(sys.argv[2]).read_text())['records']
    assert len(rows)==struct.unpack_from('<I',raw,16)[0]==156
    for i,row in enumerate(rows):
        record=raw[96+i*128:96+(i+1)*128];original=bytes.fromhex(row['cache_be_hex'])
        assert struct.unpack_from('<I',record)[0]==int(row['key'],16)
        assert record[4:36].split(b'\0')[0].decode()==row['name']
        assert record[36:124]==b''.join(original[j:j+4][::-1]for j in range(0,88,4))
    with tempfile.TemporaryDirectory(prefix='nfsmw-car-materials-') as td:
        out=Path(td)/'test'
        subprocess.run(['cc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror','-pedantic','-fsanitize=address,undefined','-fno-omit-frame-pointer','-no-pie','-I'+str(ROOT/'include'),str(ROOT/'tests/test_car_harmonic_materials.c'),str(ROOT/'source_bmw/mw_car_harmonic_materials.c'),'-lm','-o',str(out)],check=True)
        subprocess.run([str(out),sys.argv[1]],check=True)
