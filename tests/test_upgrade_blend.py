from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT=Path(__file__).resolve().parents[1]
class UpgradeBlendTests(unittest.TestCase):
    def test_endpoint_policy_fields_and_transactional_errors(self):
        with tempfile.TemporaryDirectory() as td:
            binary=Path(td)/'upgrade-blend'
            subprocess.run(['cc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror',
                '-ffp-contract=off','-fsanitize=address,undefined','-fno-omit-frame-pointer',
                '-I'+str(ROOT/'include'),str(ROOT/'source_bmw/mw_upgrade_blend.c'),
                str(ROOT/'tests/test_upgrade_blend.c'),'-lm','-o',str(binary)],check=True)
            subprocess.run([str(binary)],check=True)
