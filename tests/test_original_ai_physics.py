from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT=Path(__file__).resolve().parents[1]
class OriginalAIPhysicsTests(unittest.TestCase):
    def test_staged_control_and_single_gear_commit(self):
        with tempfile.TemporaryDirectory() as td:
            binary=Path(td)/'ai-physics'
            names=('mw_original_ai_physics','mw_original_race_ai','mw_ai_adaptive_pid',
                   'mw_physics_transmission','mw_gekko_math')
            subprocess.run(['cc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror',
                '-fno-fast-math','-ffp-contract=off','-fsanitize=address,undefined',
                '-fno-omit-frame-pointer','-ffunction-sections','-fdata-sections',
                '-I'+str(ROOT/'include'),*[str(ROOT/'source_bmw'/(n+'.c')) for n in names],
                str(ROOT/'tests/test_original_ai_physics.c'),'-Wl,--gc-sections','-lm','-o',str(binary)],check=True)
            subprocess.run([str(binary)],check=True)
