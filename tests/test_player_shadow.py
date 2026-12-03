#!/usr/bin/env python3
"""Private packets, ASan/UBSan, real producer and explicit GPU/app-view mocks."""
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
def main(sun,bounds):
    root=Path(__file__).resolve().parents[1]
    with tempfile.TemporaryDirectory() as td:
        private=Path(td)/'sd';(private/'shadow').mkdir(parents=True);(private/'shadow-bounds').mkdir()
        shutil.copyfile(sun,private/'sun.nsu');shutil.copyfile(Path(bounds)/'carshadow.t3x',private/'shadow/carshadow.t3x')
        for model in ('BMWM3GTRE46','COBALTSS','GTI','IS300','PUNTO'):
            shutil.copyfile(Path(bounds)/model/'body.nhb',private/'shadow-bounds'/(model+'.nhb'))
        binary=Path(td)/'test-player-shadow'
        sources=[root/'source_rockport'/s for s in ('mw_player_shadow.c','mw_ambient_shadow_render.c')]
        sources += [root/'source_bmw'/s for s in ('mw_original_ambient_shadow.c','mw_original_strip_colour.c','mw_original_shadow_view_bias.c','mw_original_sun.c','mw_header_bounds.c','mw_gekko_math.c','mw_nis_director.c','mw_nis.c')]
        subprocess.run(['cc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror','-pedantic','-ffp-contract=off',
            '-fsanitize=address,undefined','-fno-omit-frame-pointer','-no-pie','-I'+str(root/'tests/ambient_shadow_render_mock'),
            '-I'+str(root/'include'),str(root/'tests/test_player_shadow.c'),*[str(s)for s in sources],'-lm','-o',str(binary)],check=True)
        subprocess.run([str(binary),str(private)],check=True)
if __name__=='__main__':
    if len(sys.argv)!=3:raise SystemExit('Usage: test_player_shadow.py sun.nsu shadow-bounds-directory')
    main(sys.argv[1],sys.argv[2])
