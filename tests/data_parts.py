import json
from pathlib import Path
import subprocess
import sys
import tempfile
import zipfile

def run(*args, ok=True, match=""):
    p = subprocess.run([sys.executable, sys.argv[1], *map(str, args)],
                       text=True, capture_output=True)
    assert (p.returncode == 0) == ok and match in p.stdout + p.stderr, (p.stdout, p.stderr)

with tempfile.TemporaryDirectory() as t:
    tmp = Path(t)
    archive = tmp / "synthetic.zip"
    with zipfile.ZipFile(archive, "w") as z:
        z.writestr("fixture.txt", "test fixture\n" * 100)
    parts = tmp / "parts"
    output = tmp / "restored.zip"
    run("split", archive, parts, "--max-bytes", 300)
    m = parts / "manifest.json"
    info = json.loads(m.read_text())
    assert len(info["parts"]) > 3 and max(x["bytes"] for x in info["parts"]) == 300
    run("join", parts, output)
    assert output.read_bytes() == archive.read_bytes()
    run("join", parts, output, ok=False, match="already exists")
    run("split", archive, parts, "--max-bytes", 300, ok=False)
    run("split", archive, tmp / "badlimit", "--max-bytes", 4000000000, ok=False)
    iso = tmp / "not-a-pack.iso"
    iso.write_bytes(archive.read_bytes())
    run("split", iso, tmp / "notpack", ok=False, match="data ZIP")
    path = parts / info["parts"][1]["file"]
    original = path.read_bytes()
    fail = tmp / "must-not-exist.zip"
    path.unlink()
    run("join", parts, fail, ok=False, match="Missing data.part0002")
    path.write_bytes(original[:-1])
    run("join", parts, fail, ok=False, match="Wrong size")
    path.write_bytes(bytes([original[0] ^ 1]) + original[1:])
    run("join", parts, fail, ok=False, match="SHA-256 mismatch for data.part0002")
    path.write_bytes(original)
    t0 = info["sha256"]
    info["sha256"] = "0" * 64
    m.write_text(json.dumps(info))
    run("join", parts, fail, ok=False, match="Full ZIP SHA-256 mismatch")
    info["sha256"] = t0
    info["parts"][1]["file"] = "../escape"
    m.write_text(json.dumps(info))
    run("join", parts, fail, ok=False, match="unsafe part name")
    assert not fail.exists()
