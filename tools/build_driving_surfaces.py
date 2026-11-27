#!/usr/bin/env python3
"""Export source wheel/world/ground SimSurface scalars without substitutions."""
import argparse
import hashlib
import json
import math
from pathlib import Path
import struct
import zlib

from vehicle_attributes import VehicleAttributes
from vehicle_verify_original import ATTR_SHA
from vehicle_vlt_hash import vlt_hash

DOL_SHA = "33c5eae699f871beac059b6932475cad5e9f610bb2b2298e046d043757b94166"
FIELDS = ("LATERAL_GRIP", "DRIVE_GRIP", "ROLLING_RESISTANCE", "STICK",
          "WORLD_FRICTION", "GROUND_FRICTION")


def build(attributes):
    raw = attributes.read_bytes()
    if hashlib.sha256(raw).hexdigest() != ATTR_SHA:
        raise ValueError("Unknown original attributes revision")
    database = VehicleAttributes(raw)
    rows = []
    for (kind, key), row in database.collections.items():
        if kind != vlt_hash("simsurface"):
            continue
        fields = {name: database.field_value(row, name) for name in FIELDS}
        values = [fields[name]["value"] for name in FIELDS]
        if not all(isinstance(v, (int, float)) and math.isfinite(v) and v >= 0 for v in values):
            raise ValueError("Invalid original SimSurface scalar")
        rows.append(dict(key=key, name=database.label(key), values=values, fields=fields))
    rows.sort(key=lambda row: row["key"])
    unknown = vlt_hash("unknown")
    if not rows or len(rows) > 256 or unknown not in {row["key"] for row in rows}:
        raise ValueError("Incomplete original surface catalogue")
    records = b"".join(struct.pack("<I6f", row["key"], *row["values"]) for row in rows)
    header = (struct.pack("<4sIII", b"NDS1", 1, len(rows), unknown) +
              bytes.fromhex(ATTR_SHA) + bytes.fromhex(DOL_SHA) +
              struct.pack("<I", zlib.crc32(records)) + bytes(12))
    data = header + records
    return data, dict(schema=1, attributes_sha256=ATTR_SHA, dol_sha256=DOL_SHA,
                      unknown_key=f"{unknown:08x}", fields=FIELDS, surfaces=rows,
                      sha256=hashlib.sha256(data).hexdigest())


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("attributes", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    data, report = build(args.attributes)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_bytes(data)
    args.output.with_suffix(".json").write_text(json.dumps(report, indent=2) + "\n")
    print(json.dumps({key: value for key, value in report.items() if key != "surfaces"}))
