"""Exercise saving under a rename contract that rejects existing destinations."""
from pathlib import Path
import subprocess
import tempfile

ROOT=Path(__file__).resolve().parents[1]
if __name__=='__main__':
    with tempfile.TemporaryDirectory(prefix='nfsmw-alias-files-') as tmp:
        root=Path(tmp);saves=root/'saves';saves.mkdir();binary=root/'test'
        subprocess.run(['cc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror',
            '-fsanitize=address,undefined','-fno-omit-frame-pointer','-no-pie',
            '-I'+str(ROOT/'include'),str(ROOT/'tests/test_alias_files.c'),
            str(ROOT/'source_bmw/mw_alias.c'),str(ROOT/'source_bmw/mw_alias_files.c'),
            '-Wl,--wrap=rename','-o',str(binary)],check=True)
        subprocess.run([str(binary),str(saves)+'/'],check=True)
