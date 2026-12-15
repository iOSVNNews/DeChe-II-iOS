from pathlib import Path
import stat
import subprocess
import sys
import tempfile
import zipfile
import zlib

stem = "resources/_common/dat/"
stock = stem + "empires2_x2_p1.dat"
z = zlib.compressobj(wbits=-15)
dat = z.compress(b"VER 7.7\0Synthetic") + z.flush()

def create(path, entries):
    with zipfile.ZipFile(path, "w") as out:
        for name, body in entries:
            out.writestr(name, body)
    return path

def run(zip_path, target, code, *args):
    p = subprocess.run([sys.argv[1], str(zip_path), str(target), *args],
                       capture_output=True, text=True)
    assert p.returncode == code, (code, p.returncode, p.stdout, p.stderr)
    if code != 4:
        assert not target.with_name("." + target.name + ".import").exists()
    if code not in (0,4):
        assert not target.exists()

with tempfile.TemporaryDirectory() as t:
    tmp = Path(t)
    good = create(tmp / "source.zip", [("resources/", b""), (stock, dat),
                                        ("resources/_common/demo.sld", b"synthetic only")])
    parts = tmp / "parts"
    joined = tmp / "joined.zip"
    subprocess.run([sys.executable, sys.argv[2], "split", str(good), str(parts),
                    "--max-bytes", "102"], check=True)
    subprocess.run([sys.executable, sys.argv[2], "join", str(parts), str(joined)], check=True)
    active = tmp / "v1"
    run(joined, active, 0)
    assert (active / stock).read_bytes() == dat
    run(good, active, 4)
    assert (active / stock).read_bytes() == dat
    run(good, tmp / "too-big", 3, "3")
    run(create(tmp / "other.zip", [(stem + "empires2_x1_p1.dat", dat)]), tmp / "hd", 2)
    run(create(tmp / "bad-dat.zip", [(stock, b"bad dat")]), tmp / "bad", 2)
    run(create(tmp / "unsafe.zip", [(stock, dat), ("resources/../not-in-data.txt", b"bad")]), tmp / "unsafe", 1)
    run(create(tmp / "collision.zip", [(stock, dat), ("resources/_COMMON/demo.sld", b"bad")]), tmp / "collision", 1)
    run(create(tmp / "exe.zip", [(stock, dat), ("resources/installer.exe", b"not runnable")]), tmp / "installer", 1)
    link = zipfile.ZipInfo("resources/link"); link.create_system = 3
    link.external_attr = (stat.S_IFLNK | 0o777) << 16
    run(create(tmp / "link.zip", [(stock, dat), (link, b"content")]), tmp / "link", 1)
    corrupted = (tmp / "crc.zip")
    corrupted.write_bytes(good.read_bytes().replace(b"synthetic only", b"xynthetic only", 1))
    run(corrupted, tmp / "crc", 1)
