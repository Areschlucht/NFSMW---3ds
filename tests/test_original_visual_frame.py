#!/usr/bin/env python3
"""Sanitizer fixtures for source visual treatment's explicit framebuffer boundaries."""
from pathlib import Path
import subprocess
import sys
import tempfile
ROOT=Path(__file__).resolve().parents[1]
def verify(packet):
    with tempfile.TemporaryDirectory(prefix='nfsmw-visual-frame-')as tmp:
        binary=Path(tmp)/'test'
        subprocess.run(['cc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror','-pedantic','-ffp-contract=off','-fsanitize=address,undefined','-fno-omit-frame-pointer','-no-pie','-I'+str(ROOT/'include'),str(ROOT/'source_bmw/mw_original_visual_look.c'),str(ROOT/'source_bmw/mw_original_visual_frame.c'),str(ROOT/'tests/test_original_visual_frame.c'),'-lm','-o',str(binary)],check=True)
        subprocess.run([str(binary),str(packet)],check=True)
if __name__=='__main__':verify(Path(sys.argv[1]))
