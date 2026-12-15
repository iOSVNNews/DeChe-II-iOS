#!/usr/bin/env python3
"""Split a local, authorized ZIP into numbered transport parts, or verify/rejoin it."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import stat
import sys
import tempfile
import zipfile

MAX_PART = 3_800_000_000
MAX_COUNT = 4096
BLOCK = 1 << 20
MANIFEST_LIMIT = 1 << 20
PART_FORMAT = "deche2-zip-parts/1"

def expected_name(index):
    return f"data.part{index:04d}"

def reject(test, message):
    if test:
        raise ValueError(message)

def regular(path):
    info = path.lstat()
    reject(not stat.S_ISREG(info.st_mode), f"Not a regular file: {path.name}")
    return info

def check_space(directory, bytes_required):
    reject(shutil.disk_usage(directory).free < bytes_required, "Not enough free space")

def transfer(src, dst, amount, global_hash):
    part_hash = hashlib.sha256()
    while amount:
        block = src.read(min(amount, BLOCK))
        reject(not block, "Unexpected end of file")
        dst.write(block)
        part_hash.update(block)
        global_hash.update(block)
        amount -= len(block)
    return part_hash.hexdigest()

def split(source, out, part_size):
    reject(not 1 <= part_size <= MAX_PART, "Invalid part size")
    size = regular(source).st_size
    reject(source.suffix.lower() != ".zip" or not zipfile.is_zipfile(source),
           "Choose a prepared data ZIP, not an ISO, installer, or RAR")
    reject(not 0 < size <= part_size * MAX_COUNT, "Archive exceeds part count limit")
    check_space(out.parent, size)
    out.mkdir()
    created = []
    try:
        whole = hashlib.sha256()
        parts = []
        with source.open("rb") as src:
            remaining = size
            while remaining:
                count = min(remaining, part_size)
                name = expected_name(len(parts) + 1)
                path = out / name
                with path.open("xb") as dst:
                    created.append(path)
                    digest = transfer(src, dst, count, whole)
                parts.append({"file": name, "bytes": count, "sha256": digest})
                remaining -= count
            reject(src.read(1), "Source size changed during split")
        manifest = {"format": PART_FORMAT, "bytes": size, "part_limit": part_size,
                    "sha256": whole.hexdigest(), "parts": parts}
        contents = json.dumps(manifest, indent=2, ensure_ascii=True) + "\n"
        temporary = out / "manifest.tmp"
        with temporary.open("x", encoding="utf-8", newline="\n") as f:
            created.append(temporary)
            f.write(contents)
        temporary.rename(out / "manifest.json")
        return len(parts)
    except BaseException:
        for part in reversed(created):
            part.unlink(missing_ok=True)
        if not any(out.iterdir()):
            out.rmdir()
        raise

def integer(obj, key, minimum, maximum):
    v = obj.get(key)
    reject(type(v) is not int or not minimum <= v <= maximum, f"Invalid {key}")
    return v

def sha(obj):
    d = obj.get("sha256")
    reject(not isinstance(d, str) or re.fullmatch(r"[a-f0-9]{64}", d) is None,
           "Invalid SHA-256")
    return d

def no_dupes(pairs):
    data = {}
    for key, value in pairs:
        reject(key in data, f"Duplicate manifest field: {key}")
        data[key] = value
    return data

def load_manifest(path):
    reject(regular(path).st_size > MANIFEST_LIMIT, "Manifest too large")
    with path.open("rb") as f:
        payload = f.read(MANIFEST_LIMIT + 1)
    reject(len(payload) > MANIFEST_LIMIT, "Manifest too large")
    obj = json.loads(payload, object_pairs_hook=no_dupes)
    reject(not isinstance(obj, dict) or obj.get("format") != PART_FORMAT, "Unknown manifest")
    limit = integer(obj, "part_limit", 1, MAX_PART)
    size = integer(obj, "bytes", 1, limit * MAX_COUNT)
    total = sha(obj)
    parts = obj.get("parts")
    reject(not isinstance(parts, list) or len(parts) != (size + limit - 1)//limit,
           "Wrong number of parts")
    valid = []
    remaining = size
    for i, part in enumerate(parts, 1):
        name = expected_name(i)
        reject(not isinstance(part, dict) or part.get("file") != name,
               f"Wrong or unsafe part name; expected {name}")
        count = min(remaining, limit)
        integer(part, "bytes", count, count)
        valid.append((name, count, sha(part)))
        remaining -= count
    return size, total, valid

def join(folder, output):
    reject(output.suffix.lower() != ".zip", "Choose an output .zip file")
    reject(os.path.lexists(output), "Output already exists")
    size, total, parts = load_manifest(folder / "manifest.json")
    for name, count, _ in parts:
        path = folder / name
        reject(not path.exists(), f"Missing {name}")
        reject(regular(path).st_size != count, f"Wrong size for {name}")
    check_space(output.parent, size)
    whole = hashlib.sha256()
    with tempfile.TemporaryDirectory(prefix=".deche2-join-", dir=output.parent) as staging:
        temp = Path(staging) / "pending.zip"
        with temp.open("xb") as dst:
            for name, count, digest in parts:
                with (folder / name).open("rb") as src:
                    actual = transfer(src, dst, count, whole)
                    reject(src.read(1) or actual != digest, f"SHA-256 mismatch for {name}")
        reject(whole.hexdigest() != total, "Full ZIP SHA-256 mismatch")
        reject(not zipfile.is_zipfile(temp), "Joined data is not a valid ZIP container")
        # Publish on the same filesystem without replacing somebody's existing ZIP.
        os.link(temp, output)

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    actions = parser.add_subparsers(dest="command", required=True)
    split_args = actions.add_parser("split")
    split_args.add_argument("source", type=Path)
    split_args.add_argument("output_directory", type=Path)
    split_args.add_argument("--max-bytes", type=int, default=MAX_PART)
    join_args = actions.add_parser("join")
    join_args.add_argument("parts_directory", type=Path)
    join_args.add_argument("output_zip", type=Path)
    args = parser.parse_args()
    try:
        if args.command == "split":
            count = split(args.source, args.output_directory, args.max_bytes)
            print(f"{count} parts; keep manifest.json with all parts")
        else:
            join(args.parts_directory, args.output_zip)
            print("Verified and joined ZIP")
        return 0
    except (OSError, ValueError) as exc:
        print(exc, file=sys.stderr)
        return 1

if __name__ == "__main__":
    raise SystemExit(main())
