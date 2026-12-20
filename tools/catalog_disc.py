"""Audit the private USA source and staged runtime. Emit metadata only."""
import argparse
import csv
import hashlib
import json
import re
from collections import Counter, defaultdict
from pathlib import Path
from nfs_jdlz import decompress
from audit_whole_game import directory_records, name_hash, ZDIR_SHA, DOL_SHA256


def read(path):
    return json.loads(path.read_text(encoding="utf-8-sig"))


def check(ok, item):
    if not ok:
        raise ValueError(f"Verification failed: {item}")


def digest(path):
    with path.open("rb") as f:
        return hashlib.file_digest(f, "sha256").hexdigest()


def write(path, rows):
    with path.open("w", newline="", encoding="utf-8-sig") as f:
        w = csv.DictWriter(f, fieldnames=rows[0])
        w.writeheader()
        w.writerows(rows)


def audit(research, uploads, runtime, out):
    out.mkdir(exist_ok=True, parents=True)
    metadata = research / "whole-game-metadata-20261103"
    pieces = research / "remaining-game-files"
    archives = research / "original-archives"
    files = {}
    disc = []
    for item in read(metadata / "disc-file-list.json"):
        name = item["Path"]
        check(name == Path(name).name and name not in files, name)
        p = archives / name
        if not p.exists():
            p, = uploads.glob("*/" + name)
        check(p.stat().st_size == item["Bytes"], name)
        files[name] = p
        disc.append(dict(file=name, bytes=p.stat().st_size, sha256=digest(p)))
    hashes = {x["file"]: x["sha256"] for x in disc}
    check(hashes["Speed.dol"] == DOL_SHA256 and hashes["ZDIR.BIN"] == ZDIR_SHA, "USA revision")
    parts = []
    for index in range(4):
        name = f"ZZDATA{index}.BIN"
        m = read(pieces / (name + ".parts.json"))
        check(m["Source"] == name and m["SHA256"] == hashes[name] and
              m["ZdirSHA256"] == ZDIR_SHA, name)
        pos = 0
        with files[name].open("rb") as f:
            for i, part in enumerate(m["Parts"]):
                piece = pieces / f"{name}.part{i:02}.bin"
                check(piece.name == part["File"] and part["Offset"] == pos and
                      piece.stat().st_size == part["Bytes"] and
                      digest(piece) == part["SHA256"] ==
                      hashlib.sha256(f.read(part["Bytes"])).hexdigest(), piece)
                parts.append(dict(archive=name, **part))
                pos += part["Bytes"]
        check(pos == m["Bytes"] == files[name].stat().st_size, name)

    entries = directory_records(files["ZDIR.BIN"].read_bytes())
    counts = Counter(x["hash"] for x in entries)
    candidates = defaultdict(set)

    def add(name):
        if name.startswith("@") or not name.isascii():
            return
        name = name.upper().replace("/", "\\")
        key = f"{name_hash(name):08x}"
        if key in counts:
            candidates[key].add(name)

    for row in csv.DictReader((research / "named-assets.csv").open()):
        add(row["name_candidate"])
    for row in read(research / "all-car-candidates/manifest.json")["entries"]:
        add(row["candidate_name"])
    for row in read(research / "game-audio/inventory.json")["resolved"]:
        add(row["candidate_name"])
    for row in read(metadata / "import-verification.json")["payloads"]:
        add(row["entry"])
    for path in (research / "cutscenes").glob("*.vp6"):
        add("MOVIES/" + path.name)
    for path in (research / "full-music").glob("*.MU*"):
        add("SOUND/PFDATA/" + path.name)
    for src in [files["Speed.dol"], research / "driving-engine/bin-fixed.bin"]:
        for raw in re.findall(rb'[A-Za-z0-9_./\\ -]{5,150}', src.read_bytes()):
            name = raw.decode().strip()
            add(name)
            if name.upper().startswith("MOVIES"):
                add(name + "_english_ntsc.vp6")
            if re.fullmatch(r"[a-zA-Z0-9_]{3,30}", name):
                for leaf in ("GEOMETRY", "TEXTURES", "VINYLS", "PREVINYL"):
                    add(f"CARS/{name}/{leaf}.BIN")
    for manifest in uploads.glob("*/manifest-*.json"):
        for record in read(manifest):
            add(record["Entry"])
    for model in ("L2RA", "L2RA_VM_NGC", "STREAML2RA"):
        add(f"TRACKS/{model}.BUN")
    for number in range(100):
        for stem in ("IntroNIS", "IntroNISBL", "IntroNISToll"):
            add(f"SOUND/NISRevData/{stem}{number:02}.BIN")
        add(f"GLOBAL/HUDS_Custom_{number:02}.BIN")
    for name in ("speed.elf", "speed.map", "speed.dol", "speed_debug.elf"):
        add(name)
    for path in Path(__file__).parent.glob("*.ps1"):
        for name in re.findall(r"[A-Za-z0-9_]+(?:\\[A-Za-z0-9_.-]+)+", path.read_text()):
            add(name)
    rows = []
    for entry in entries:
        name = f"ZZDATA{entry['archive']}.BIN"
        key = entry["hash"]
        with files[name].open("rb") as f:
            f.seek(entry["offset_bytes"])
            data = f.read(entry["bytes"])
        check(len(data) == entry["bytes"], entry)
        head = data[:4]
        prefix = data[:8192]
        if prefix[8:12] == b"JDLZ":
            length = int.from_bytes(prefix[20:24], "little")
            try:
                prefix = decompress(data[8:8+length], 1024*1024)
            except ValueError:
                pass
        for match in re.findall(rb"MINI_MAP_[A-Za-z0-9_]+", prefix):
            add("TRACKS/L2RA/" + match.decode() + ".BIN")
        for model in re.findall(rb"(?i)Vehicles\\Cars\\MW\\([A-Za-z0-9_]+)\\", prefix):
            for leaf in ("GEOMETRY", "TEXTURES", "VINYLS", "PREVINYL"):
                add(f"CARS/{model.decode()}/{leaf}.BIN")
        for stem in re.findall(rb"[A-Za-z0-9_]{5,80}", prefix if head.hex()=="1040e300" else b""):
            add("SOUND/NISRevData/" + stem.decode() + ".BIN")
            add("SOUND/NISRevData/" + stem.decode().split("_Car")[0] + ".BIN")
        hint = ""
        if head == b"\x7fELF":
            hint = "ELF executable"
        elif head.hex() == "000030b3":
            hint = " / ".join(x.decode() for x in re.findall(rb"[ -~]{5,}", prefix[:240])[:2])
        elif head.hex() == "1040e300":
            strings = re.findall(rb"[A-Za-z0-9_]{5,}", prefix[:512])
            hint = strings[0].decode() if strings else ""
        elif head == b"ABKC":
            hint = "Audio bank"
        elif head == b"Gnsu":
            hint = "Engine audio"
        rows.append(dict(archive=name, offset=entry["offset_bytes"], bytes=len(data),
                         zdir_offset=entry["directory_record_offset"], name_hash=key,
                         same_hash_records=counts[key], candidate_paths="", content_hint=hint,
                         header_hex=head.hex(), signature=head.decode() if head.isalpha() else "",
                         sha256=hashlib.sha256(data).hexdigest()))
    for row in rows:
        row["candidate_paths"] = " | ".join(sorted(candidates[row["name_hash"]]))
    runtime_rows = read(runtime / "integration-assets.json")["files"]
    for row in runtime_rows:
        p = (runtime / row["path"]).resolve()
        check(p.is_relative_to(runtime.resolve()) and p.stat().st_size == row["bytes"]
              and digest(p) == row["sha256"], p)
    write(out/"disc.csv", disc)
    write(out/"parts.csv", parts)
    write(out/"archive.csv", rows)
    write(out/"runtime.csv", runtime_rows)
    summary = dict(disc_files=len(disc), parts=len(parts), records=len(rows),
                   unique_hashes=len(counts), named=sum(bool(r["candidate_paths"]) for r in rows),
                   empty=sum(not r["bytes"] for r in rows), staged=len(runtime_rows))
    print(summary)
    (out/"summary.json").write_text(json.dumps(summary, indent=2))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ("research", "uploads", "runtime", "out"):
        parser.add_argument(key, type=Path)
    audit(**vars(parser.parse_args()))
