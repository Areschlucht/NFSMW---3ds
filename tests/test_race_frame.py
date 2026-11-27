import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


class RaceFrameTests(unittest.TestCase):
    @unittest.skipUnless(shutil.which("cc"), "host compiler unavailable")
    def test_chronological_knockout_and_whole_frame_rollback(self):
        modules = ("mw_race_frame", "mw_playable_race", "mw_race_session",
                   "mw_race_progress", "mw_race_knockout", "mw_race_countdown",
                   "mw_event_catalog", "mw_alias", "mw_story_tutorial")
        with tempfile.TemporaryDirectory() as directory:
            executable = Path(directory) / "frame"
            subprocess.run([
                "cc", "-std=c11", "-O1", "-Wall", "-Wextra", "-Werror",
                "-pedantic", "-ffp-contract=off", "-I" + str(ROOT / "include"),
                *(str(ROOT / "source_bmw" / (name + ".c")) for name in modules),
                str(ROOT / "tests/test_race_frame.c"), "-lm", "-o", str(executable),
            ], check=True)
            subprocess.run([str(executable)], check=True)


if __name__ == "__main__":
    unittest.main()
