"""Run native integration contracts with locally supplied source-bound assets.

The fixtures contain game data and are intentionally absent from Git.
Set NFSMW_PHYSICS_FIXTURES to the directory containing bmwm3gtre46 sidecars.
"""
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
FIXTURES = Path(os.environ.get(
    "NFSMW_PHYSICS_FIXTURES",
    "/workspace/port-research/roster-physics/native-v1",
))
MODULES = """mw_vehicle_dynamics mw_physics_contact_scale mw_physics_ground
mw_physics_contact_geometry mw_physics_contact_frame mw_physics_suspension
mw_physics_contact mw_physics_brakes mw_physics_lateral mw_physics_friction
mw_physics_tires mw_physics_transmission_distribution mw_physics_transmission
mw_physics_engine mw_gekko_math mw_ai_adaptive_pid mw_original_race_ai mw_vehicle_runtime mw_original_vehicle_mechanical
mw_original_power mw_original_player_input mw_original_rigid_body mw_physics_grip
mw_physics_transmission_engine mw_physics_transmission_auto
mw_physics_transmission_policy mw_physics_transmission_nos mw_driving_backend
mw_vehicle_world mw_vehicle_world_intersection mw_body_collision_shapes""".split()


class DrivingBackendTests(unittest.TestCase):
    @unittest.skipUnless(shutil.which("cc"), "host C compiler unavailable")
    def test_source_profile_transactions_and_required_phases(self):
        fixtures = [FIXTURES / ("bmwm3gtre46" + suffix)
                    for suffix in (".nvr", ".ndp", ".mmp", ".bnd")]
        if not all(path.is_file() for path in fixtures):
            self.skipTest("set NFSMW_PHYSICS_FIXTURES to private source-bound assets")
        with tempfile.TemporaryDirectory() as directory:
            for test in ("test_vehicle_runtime", "test_driving_backend"):
                with self.subTest(contract=test):
                    executable = Path(directory) / test
                    subprocess.run([
                        "cc", "-std=c11", "-O1", "-Wall", "-Wextra", "-Werror",
                        "-ffp-contract=off", "-I" + str(ROOT / "include"),
                        *(str(ROOT / "source_bmw" / (name + ".c")) for name in MODULES),
                        str(ROOT / "tests" / (test + ".c")), "-lm", "-o", str(executable),
                    ], check=True)
                    inputs = fixtures[:1] if test == "test_vehicle_runtime" else fixtures
                    subprocess.run([str(executable), *map(str, inputs)], check=True)


if __name__ == "__main__":
    unittest.main()
