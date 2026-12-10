"""The failure reason must render safely without changing ordinary driving UI."""
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
if __name__ == '__main__':
    with tempfile.TemporaryDirectory(prefix='nfsmw-map-failure-ui-') as tmp:
        binary = Path(tmp)/'test'
        subprocess.run(['cc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror',
            '-fsanitize=address,undefined','-fno-omit-frame-pointer','-no-pie',
            '-I'+str(ROOT/'include'),str(ROOT/'tests/test_map_failure_ui.c'),
            *[str(ROOT/'source_bmw'/name) for name in ('mw_ui.c','mw_menu_icons.c','mw_menu_layout.c')],
            '-lm','-o',str(binary)],check=True)
        subprocess.run([str(binary)],check=True)
