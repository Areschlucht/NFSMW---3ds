#!/usr/bin/env python3
"""Export source owner sidecars for the exact admitted NVR roster/bindings."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import struct

from build_vehicle_source import export


def build(attributes, dol, profiles, output):
    manifest = json.loads((profiles / "manifest.json").read_text())
    output.mkdir(parents=True, exist_ok=True)
    results = {}
    for name, selection in sorted(manifest["profiles"].items()):
        if not re.fullmatch(r"[a-z0-9_-]{1,63}", name):
            raise ValueError("Invalid source profile filename")
        profile = json.loads((profiles / (name + ".json")).read_text())
        level = profile["component_bindings"]["chassis"]["upgrade_index"]
        data, report = export(attributes, dol, name, level)
        runtime = (profiles / selection["runtime_file"]).read_bytes()
        if len(runtime) != 1084 or struct.unpack_from("<I", data, 16)[0] != struct.unpack_from("<I", runtime, 16)[0]:
            raise ValueError("Source physical profile identity mismatch: " + name)
        if struct.unpack_from("<I", data, 20)[0] != struct.unpack_from("<I", runtime, 128 + 28)[0]:
            raise ValueError("Source chassis RefSpec mismatch: " + name)
        destination = output / (name + ".nvp")
        destination.write_bytes(data)
        destination.with_suffix(".json").write_text(json.dumps(report, indent=2) + "\n")
        results[name] = dict(file=destination.name, physical_key=selection["physical_key"],
                             chassis_upgrade_index=level, sha256=hashlib.sha256(data).hexdigest())
    result = dict(schema=1, profiles=results, source_profiles_sha256=hashlib.sha256(
        (profiles / "manifest.json").read_bytes()).hexdigest())
    (output / "manifest.json").write_text(json.dumps(result, indent=2) + "\n")
    return result


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for argument in ("attributes", "dol", "profiles", "output"):
        parser.add_argument("--" + argument, type=Path, required=True)
    args = parser.parse_args()
    result = build(args.attributes, args.dol, args.profiles, args.output)
    print(json.dumps(dict(profiles=len(result["profiles"]), output=str(args.output))))
