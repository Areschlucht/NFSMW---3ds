from pathlib import Path
import subprocess
import tempfile
import unittest
ROOT=Path(__file__).resolve().parents[1]
class UpgradePartsTests(unittest.TestCase):
    def test_source_maximum_endpoint_binding_and_malformed_packets(self):
        with tempfile.TemporaryDirectory() as td:
            binary=Path(td)/'parts'
            subprocess.run(['cc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror','-ffp-contract=off',
                            '-fsanitize=address,undefined','-fno-omit-frame-pointer','-I'+str(ROOT/'include'),
                            str(ROOT/'source_bmw/mw_upgrade_parts.c'),str(ROOT/'source_bmw/mw_upgrade_blend.c'),
                            str(ROOT/'tests/test_upgrade_parts.c'),'-lm','-o',str(binary)],check=True)
            subprocess.run([str(binary)],check=True)
