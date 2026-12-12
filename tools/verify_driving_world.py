#!/usr/bin/env python3
"""Build/run native source-physics trajectory on real private Rockport assets.

This exercises the current port's static-world driving integration, not a
separate demo and not a claim of full original-game trajectory parity.
"""
import argparse
import json
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[1]


def source_modules():
    modules = [*sorted((ROOT / "source_bmw").glob("mw_physics_*.c"))]
    names = (
        "mw_driving_world", "mw_driving_session", "mw_driving_backend", "mw_vehicle_source",
        "mw_vehicle_runtime", "mw_vehicle_dynamics", "mw_vehicle_initialization", "mw_vehicle_body_spec",
        "mw_world_cache", "mw_world_position_global", "mw_world_state", "mw_wheel_world",
        "mw_pursuit_world_ray", "mw_world_raycast", "mw_world_raycast_grid", "mw_world_segment_cache",
        "mw_body_ground2d", "mw_body_world", "mw_body_end_frame", "mw_vehicle_world",
        "mw_vehicle_world_intersection", "mw_body_collision_shapes", "mw_body_collision_response",
        "mw_body_collision", "mw_chassis_tail", "mw_original_rigid_body", "mw_original_player_input",
        "mw_original_vehicle_mechanical", "mw_original_power", "mw_original_race_ai", "mw_ai_adaptive_pid", "mw_gekko_math", "mw_event_catalog",
        "world_collision_runtime", "world_collision_query",
    )
    modules += [ROOT / "source_bmw" / (name + ".c") for name in names]
    return modules


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--world", type=Path, required=True)
    parser.add_argument("--grid", type=Path, required=True)
    parser.add_argument("--surfaces", type=Path, required=True)
    parser.add_argument("--profiles", type=Path, required=True)
    parser.add_argument("--profile", default="m3gtre46careerstart")
    parser.add_argument("--bounds", default="bmwm3gtre46")
    parser.add_argument("--spec", type=Path, required=True)
    parser.add_argument("--owner", type=Path, required=True)
    parser.add_argument("--events", type=Path, required=True)
    parser.add_argument("--activation", type=Path, required=True)
    parser.add_argument("--event", default="f7e4440a")
    parser.add_argument("--ticks", type=int, default=1500)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--sanitize", action="store_true")
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    modules = source_modules()
    executable = args.output / ("trajectory-sanitize" if args.sanitize else "trajectory")
    flags = ["-O1", "-g", "-fsanitize=address,undefined", "-fno-omit-frame-pointer"] if args.sanitize else ["-O2"]
    subprocess.run([
        "cc", "-std=c11", *flags, "-Wall", "-Wextra", "-Werror", "-fno-fast-math",
        "-ffp-contract=off", "-ffunction-sections", "-fdata-sections", "-I" + str(ROOT / "include"),
        *(str(module) for module in modules), str(ROOT / "tests/test_driving_world.c"),
        "-Wl,--gc-sections", "-lm", "-o", str(executable),
    ], check=True)
    csv = args.output / ("trajectory-sanitize.csv" if args.sanitize else "trajectory.csv")
    command = [str(executable), str(args.world), str(args.grid), str(args.surfaces), str(args.profiles),
               args.profile, args.bounds, str(args.spec), str(args.owner), str(args.events),
               str(args.activation), args.event, str(args.ticks), str(csv)]
    result = subprocess.run(command, text=True, capture_output=True)
    if result.returncode:
        raise RuntimeError(f"Native trajectory rejected ({result.returncode}):\n{result.stderr}{result.stdout}")
    report = json.loads(result.stdout)
    report.update(event=args.event, profile=args.profile, csv=str(csv),
                  limits=["Real original static grid/NWC/BND/surfaces and source numerical pipeline",
                          "Original world objects/moving pairs and event-owner gameplay consumers remain separate",
                          "Not a full original-game trajectory or hardware performance comparison"])
    destination = args.output / ("report-sanitize.json" if args.sanitize else "report.json")
    destination.write_text(json.dumps(report, indent=2) + "\n")
    print(json.dumps(report, indent=2))


if __name__ == "__main__":
    main()
