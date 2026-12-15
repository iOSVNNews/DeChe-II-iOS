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

    def preview(geometry, mask, layer_header, commands, blocks):
        x0, y0, x1, y1 = layer_header
        fixture = struct.pack("<4s4HI", b"SLDX", 4, 1, 0, 16, 0xff000000)
        payload = struct.pack("<4HBBH", x0, y0, x1, y1, mask, 0, len(commands)//2) + commands + blocks
        path.write_bytes(fixture + frame(*geometry, 0, 0, 1, 0) + layer(payload))
        return subprocess.run([sys.argv[1], "--pam", "0", str(path)], capture_output=True)
    rb = struct.pack("<HHI", 0xf800, 0x001f, 0xe4)
    got = preview((8, 4), 0, (0, 0, 8, 4), b"\x01\x01", rb)
    assert got.returncode == 0, got
    rgba = got.stdout.split(b"ENDHDR\n")[1]
    assert len(rgba) == 8*4*4 and not any(rgba[:16])
    assert tuple(rgba[16:32]) == (255,0,0,255, 0,0,255,255, 170,0,85,255, 85,0,170,255)
    transparent = struct.pack("<HHI", 0, 0xffff, 0xffffffff)
    got = preview((4, 4), 0, (0, 0, 4, 4), b"\x00\x01", transparent)
    assert got.returncode == 0 and not any(got.stdout.split(b"ENDHDR\n")[1])
    for mask, box, commands, blocks in [(0,(0,0,4,8),b"\0\1",rb),
        (0,(0,0,4,4),b"\1\1",rb), (0,(0,0,4,4),b"\0\1",rb[:-1]),
        (0,(0,0,4,4),b"\0\0",rb)]:
        got=preview((4,4),mask,box,commands,blocks)
        assert got.returncode == 1 and got.stdout == b"", got


    def image_frame(canvas, box, flags, idx, cmds, blocks):
        data = struct.pack("<4HBBH", *box, flags, 0, len(cmds)//2) + cmds + blocks
        return frame(*canvas, 0, 0, 1, idx) + layer(data)
    extended_header = struct.pack("<4s4HI", b"SLDX", 4, 3, 0, 20, 0xff000000) + b"more"
    key = image_frame((8, 4), (4, 0, 8, 4), 0, 0, b"\0\1", rb)
    delta = image_frame((8, 4), (0, 0, 8, 4), 128, 1, b"\2\0", b"")
    reset = image_frame((8, 4), (0, 0, 8, 4), 128, 0, b"\2\0", b"")
    path.write_bytes(extended_header + key + delta + reset)
    def at(index):
        got = subprocess.run([sys.argv[1], "--pam", str(index), str(path)], capture_output=True)
        assert got.returncode == 0, got
        return got.stdout.split(b"ENDHDR\n")[1]
    assert at(0) == at(1)
    assert at(1)[16:20] == bytes((255,0,0,255)) and not any(at(1)[:16])
    assert not any(at(2))
    path.write_bytes(extended_header + delta + key + reset)
    assert subprocess.run([sys.argv[1], "--pam", "0", str(path)], capture_output=True).returncode == 1

    # Opaque unit over the left block, BC4 opacity visible on the right.
    def graphics(box, flags, command, block):
        return layer(struct.pack("<4HBBH", *box, flags, 0, 1) + command + block)
    shadow_header=struct.pack("<4s4HI", b"SLDX",4,2,0,16,0xff000000)
    shadow_pixels=bytes((128,20))+b"\0"*6
    first=frame(8,4,0,0,3,0)+graphics((0,0,4,4),0,b"\0\1",rb)+graphics((4,0,8,4),0,b"\0\1",shadow_pixels)
    second=frame(8,4,0,0,3,1)+graphics((0,0,4,4),128,b"\1\0",b"")+graphics((4,0,8,4),128,b"\1\0",b"")
    path.write_bytes(shadow_header+first+second)
    def with_shadow(i):
        got=subprocess.run([sys.argv[1],"--pam-shadow",str(i),str(path)],capture_output=True)
        assert got.returncode==0, got
        return got.stdout.split(b"ENDHDR\n")[1]
    assert with_shadow(0)==with_shadow(1)
    assert with_shadow(1)[:4]==bytes((255,0,0,255))
    assert with_shadow(1)[16:20]==bytes((0,0,0,128))
    assert not any(at(1)[16:20])

    def clip(first, count):
        return subprocess.run([sys.argv[1],"--clip-check",str(first),str(count),str(path)],
                              capture_output=True,text=True)
    def digest(pixels):
        h=14695981039346656037
        for b in pixels:
            h=((h^b)*1099511628211)&0xffffffffffffffff
        return h
    result=clip(0,2)
    assert result.returncode==0 and result.stdout.splitlines()==[
        f"8,4,0,0,{digest(with_shadow(i))}" for i in (0,1)],result
    assert clip(1,1).stdout==result.stdout.splitlines(keepends=True)[1]
    for first_index,count in [(0,0),(1,2),(0,65),(4294967295,1)]:
        out=clip(first_index,count)
        assert out.returncode==1 and not out.stdout,out
    path.write_bytes(extended_header+key+delta+reset)
    def sparse(indices):
        return subprocess.run([sys.argv[1],"--sample-check",indices,str(path)],capture_output=True,text=True)
    sample=sparse("0,2")
    assert sample.returncode==0 and sample.stdout.splitlines()==[
        f"8,4,0,0,{digest(at(i))}" for i in (0,2)],sample
    for bad in ("2,0","2,2","0,3","0,",",0"):
        failure=sparse(bad)
        assert failure.returncode and not failure.stdout,failure
    path.write_bytes(shadow_header+first+second[:-1])
    assert clip(0,2).returncode==1 and not clip(0,2).stdout

    # Two marked texels (including index zero), then transparent mask texels.
    bits=0
    for index in range(16):
        bits|=(0 if index==0 else 1 if index==1 else 6) << (3*index)
    pal=pathlib.Path(d)/"test.rgb"
    colors=bytes((0,255,0))+bytes(127*3)+bytes((255,255,0))+bytes(127*3)
    pal.write_bytes(colors)
    team_block=bytes((0,128))+bits.to_bytes(6,"little")
    mask_layer=layer(struct.pack("<BBH",0,0,1)+b"\0\1"+team_block)
    team_header=struct.pack("<4s4HI", b"SLDX",4,1,0,16,0xff000000)
    path.write_bytes(team_header+frame(4,4,0,0,17,0)+graphics((0,0,4,4),0,b"\0\1",rb)+mask_layer)
    got=subprocess.run([sys.argv[1],"--pam-team","0",str(pal),str(path)],capture_output=True)
    assert got.returncode==0, got
    assert got.stdout.split(b"ENDHDR\n")[1][:12]==bytes((0,255,0,255,255,255,0,255,170,0,85,255))
    pal.write_bytes(colors[:-1])
    got=subprocess.run([sys.argv[1],"--pam-team","0",str(pal),str(path)],capture_output=True)
    assert got.returncode==1 and not got.stdout

    # Variant observed in building sprites: first frame at 14, not 16.
    compact=struct.pack("<4s5H",b"SLDX",4,2,0,14,0)+good[16:]
    found=run(compact)
    assert found.returncode==0 and found.stdout==hit.stdout, found
    starts_mid_header=compact[:10]+struct.pack("<H",13)+compact[12:]
    assert run(starts_mid_header).returncode==1
    assert run(compact[:13]).returncode==1
