"""Synthetic SLD frame tables; never bundle game assets."""
import pathlib
import struct
import subprocess
import sys
import tempfile

header = struct.pack("<4s4HI", b"SLDX", 4, 2, 0, 16, 0xff000000)
def frame(w, h, x, y, mask, idx):
    return struct.pack("<HHhhBBH", w, h, x, y, mask, 0, idx)
def layer(data):
    n = len(data) + 4
    return struct.pack("<I", n) + data + b"\0" * ((-n) % 4)
good = header + frame(200, 100, -2, 28, 0x13, 4) + layer(b"abc") + layer(b"defgh") + layer(b"") + frame(500, 64, 125, -8, 1, 6) + layer(b"pixel")
with tempfile.TemporaryDirectory() as d:
    path = pathlib.Path(d) / 'sprite.sld'
    def run(data):
        path.write_bytes(data)
        return subprocess.run([sys.argv[1], '--frames', str(path)], capture_output=True, text=True)
    hit = run(good)
    assert hit.returncode == 0, hit
    assert "hotspot_x=-2 hotspot_y=28 layer_mask=19" in hit.stdout, hit
    assert "frames=2 layers=4 max_width=500 max_height=100" in hit.stdout, hit
    for data in [good + b"\0", good[:4] + b"\x05\x00" + good[6:], b"SLP!" + good[4:],
                 good[:24] + b"\x80" + good[25:], good[:28] + b"\xff" * 4 + good[32:],
                 good[:28] + b"\x03\0\0\0" + good[32:],
                 good[:6] + b"\0\0" + good[8:]]:
        assert run(data).returncode == 1
    for end in range(len(good)):
        assert run(good[:end]).returncode == 1, end
