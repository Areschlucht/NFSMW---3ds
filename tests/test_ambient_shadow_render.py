#!/usr/bin/env python3
"""ASan/UBSan queue/state/vertex checks using explicit GPU/import mocks."""
from pathlib import Path
import subprocess
import tempfile
def main():
    root=Path(__file__).resolve().parents[1]
    with tempfile.TemporaryDirectory() as td:
        binary=Path(td)/'test-shadow-render'
        subprocess.run(['cc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror','-pedantic','-ffp-contract=off',
            '-fsanitize=address,undefined','-fno-omit-frame-pointer','-no-pie','-I'+str(root/'tests/ambient_shadow_render_mock'),
            '-I'+str(root/'include'),str(root/'tests/test_ambient_shadow_render.c'),
            str(root/'source_rockport/mw_ambient_shadow_render.c'),str(root/'source_bmw/mw_original_strip_colour.c'),
            str(root/'source_bmw/mw_original_shadow_view_bias.c'),str(root/'source_bmw/mw_gekko_math.c'),'-lm','-o',str(binary)],check=True)
        subprocess.run([str(binary)],check=True)
if __name__=='__main__':main()
