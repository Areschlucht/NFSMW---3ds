import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


class PlayerInputWrapTests(unittest.TestCase):
    @unittest.skipUnless(shutil.which("cc"), "host compiler unavailable")
    def test_zero_clock_source_count_exceeds_ring_capacity(self):
        with tempfile.TemporaryDirectory() as directory:
            executable = Path(directory) / "wrap-test"
            subprocess.run([
                "cc", "-std=c11", "-O2", "-Wall", "-Wextra", "-Werror",
                "-ffp-contract=off", "-ffunction-sections", "-fdata-sections",
                "-I" + str(ROOT / "include"),
                str(ROOT / "source_bmw/mw_original_player_input.c"),
                str(ROOT / "tests/test_player_input_wrap.c"),
                "-Wl,--gc-sections", "-lm", "-o", str(executable),
            ], check=True)
            subprocess.run([str(executable)], check=True)


if __name__ == "__main__":
    unittest.main()
