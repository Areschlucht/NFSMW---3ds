import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


class OriginalRaceAITests(unittest.TestCase):
    @unittest.skipUnless(shutil.which("cc"), "host compiler unavailable")
    def test_source_control_state_and_late_failure_rollback(self):
        with tempfile.TemporaryDirectory() as directory:
            executable = Path(directory) / "race-ai"
            sources = [ROOT / "source_bmw" / name for name in (
                "mw_original_race_ai.c", "mw_ai_adaptive_pid.c", "mw_gekko_math.c"
            )]
            subprocess.run([
                "cc", "-std=c11", "-O1", "-g", "-Wall", "-Wextra", "-Werror",
                "-fno-fast-math", "-ffp-contract=off", "-fsanitize=address,undefined",
                "-fno-omit-frame-pointer", "-I" + str(ROOT / "include"),
                *map(str, sources), str(ROOT / "tests/test_original_race_ai.c"),
                "-lm", "-o", str(executable),
            ], check=True)
            subprocess.run([str(executable)], check=True)


if __name__ == "__main__":
    unittest.main()
