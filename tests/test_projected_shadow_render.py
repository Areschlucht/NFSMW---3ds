#!/usr/bin/env python3
"""ASan/UBSan checks of the SDK adapter with explicit queued GPU-state mocks."""
from pathlib import Path
import subprocess
import tempfile

if __name__ == '__main__':
    root=Path(__file__).resolve().parents[1]
    with tempfile.TemporaryDirectory() as td:
        binary=Path(td)/'test-projected-render'
        sources=[root/'source_rockport/mw_projected_shadow_render.c']
        sources += [root/'source_bmw'/p for p in ('mw_original_strip_colour.c','mw_original_shadow_view_bias.c','mw_gekko_math.c')]
        subprocess.run(['cc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror','-pedantic','-ffp-contract=off',
            '-fsanitize=address,undefined','-fno-omit-frame-pointer','-no-pie','-I'+str(root/'tests/ambient_shadow_render_mock'),
            '-I'+str(root/'include'),str(root/'tests/test_projected_shadow_render.c'),*[str(p) for p in sources],'-lm','-o',str(binary)],check=True)
        subprocess.run([str(binary)],check=True)
