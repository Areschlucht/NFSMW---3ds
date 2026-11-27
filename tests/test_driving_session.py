import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


class DrivingSessionTests(unittest.TestCase):
    @unittest.skipUnless(shutil.which("cc"), "host C compiler unavailable")
    def test_transactional_source_state_ownership(self):
        modules = (
            "mw_driving_session", "mw_vehicle_source", "mw_wheel_world",
            "mw_body_world", "mw_physics_transmission", "mw_physics_engine",
            "mw_gekko_math", "mw_physics_tires", "world_collision_query",
            "mw_chassis_tail", "mw_original_rigid_body", "mw_original_player_input",
            "mw_physics_contact",
        )
        with tempfile.TemporaryDirectory() as directory:
            executable = Path(directory) / "session-test"
            subprocess.run([
                "cc", "-std=c11", "-O2", "-Wall", "-Wextra", "-Werror",
                "-ffp-contract=off", "-ffunction-sections", "-fdata-sections",
                "-I" + str(ROOT / "include"),
                *(str(ROOT / "source_bmw" / (module + ".c")) for module in modules),
                str(ROOT / "tests/test_driving_session.c"), "-Wl,--gc-sections",
                "-lm", "-o", str(executable),
            ], check=True)
            subprocess.run([str(executable)], check=True)


if __name__ == "__main__":
    unittest.main()
