#!/usr/bin/env python3
"""Real private source profile/producer, with explicit app-view/GPU boundaries."""
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

if __name__ == '__main__':
    if len(sys.argv)!=2:
        raise SystemExit('Usage: test_player_projected_shadow.py PRIVATE_PROJECTED_DIRECTORY')
    root=Path(__file__).resolve().parents[1]
    with tempfile.TemporaryDirectory() as td:
        private=Path(td)/'sd/shadow';private.mkdir(parents=True)
        for name in ('projected-shadow.nkp','shadowramp.t3x'):
            shutil.copyfile(Path(sys.argv[1])/name,private/name)
        binary=Path(td)/'test-player-projected'
        sources=[root/'source_rockport/mw_player_projected_shadow.c']
        sources += [root/'source_bmw'/p for p in ('mw_original_projected_shadow.c','mw_original_ambient_shadow.c','mw_original_sun.c','mw_gekko_math.c','mw_nis_director.c','mw_nis.c')]
        subprocess.run(['cc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror','-pedantic','-ffp-contract=off',
            '-fsanitize=address,undefined','-fno-omit-frame-pointer','-no-pie','-I'+str(root/'tests/ambient_shadow_render_mock'),
            '-I'+str(root/'include'),str(root/'tests/test_player_projected_shadow.c'),*[str(p) for p in sources],'-lm','-o',str(binary)],check=True)
        subprocess.run([str(binary),str(private.parent)],check=True)
