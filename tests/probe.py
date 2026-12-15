"""Black-box cases. All DAT bytes are synthetic, never extracted game data."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import zlib

paths = {
    "definitive": "resources/_common/dat/empires2_x2_p1.dat",
    "hd": "resources/_common/dat/empires2_x1_p1.dat",
    "conquerors": "Data/empires2_x1_p1.dat",
}

def pack(raw):
    z = zlib.compressobj(wbits=-15)
    return z.compress(raw) + z.flush()

def write(root, edition, payload):
    dest = root / paths[edition]
    dest.parent.mkdir(parents=True, exist_ok=True)
    dest.write_bytes(payload)
    return dest

def run(root, code, fragment=""):
    p = subprocess.run([sys.argv[1], str(root)], capture_output=True, text=True, check=False)
    assert p.returncode == code, (p.returncode, code, p.stdout, p.stderr)
    assert fragment in (p.stdout if code == 0 else p.stderr), (fragment, p.stdout, p.stderr)

with tempfile.TemporaryDirectory(prefix="deche2-synth-") as tmp:
    t = Path(tmp)
    good = pack(b"VER 7.7\0" + bytes(71_001))
    run(t, 2, "no_supported_dat")
    run(t / "missing", 5, "unreadable")
    for edition in paths:
        write(t / edition, edition, good)
        run(t / edition, 0, f"edition={edition}\ndat_schema=7.7\n")
    sibling = t / paths["definitive"]
    write(t, "definitive", good)
    write(t, "hd", good)
    run(t, 3, "mixed_editions")
    for i, broken in enumerate((good[:-1], good + b"garbage", b"not deflate",
                                pack(b"VER A.B\0abcdefgh"), pack(b"too short")[:2],
                                pack(b"VER 7.7") + good, b"")):
        write(t / f"bad{i}", "definitive", broken)
        run(t / f"bad{i}", 4, "invalid")
    write(t / "multi-chunk", "definitive", pack(b"VER 7.77" + os.urandom(140_000)))
    run(t / "multi-chunk", 0, "dat_schema=7.77")
    if os.name != "nt":
        path = t / "link" / paths["definitive"]
        path.parent.mkdir(parents=True)
        path.symlink_to(sibling)
        run(t / "link", 5, "outside_selected")
    path = write(t / "oversized", "definitive", b"")
    with path.open("wb") as f:
        f.truncate(128 * 1024**2 + 1)
    run(t / "oversized", 4, "oversized")
