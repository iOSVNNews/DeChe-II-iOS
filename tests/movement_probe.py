"""Pass synthetic SLD through the compiled decoder and the movement preview."""
import binascii
import pathlib
import struct
import subprocess
import sys
import tempfile
import zlib

preview,reader=sys.argv[1:]
def fixture(x, y, color, frames):
    payload=struct.pack("<4HBBHBBHHI",0,0,4,4,0,0,1,0,1,color,0,0)
    length=4+len(payload)
    layer=struct.pack("<I",length)+payload+b"\0"*((-length)%4)
    return (struct.pack("<4s4HI",b"SLDX",4,frames,0,16,0xff000000)
            + (struct.pack("<HHhhBBH",4,4,x,y,1,0,0)+layer)*frames)

with tempfile.TemporaryDirectory() as d:
    base=pathlib.Path(d)
    idle,walk,out=(base/f for f in ("idle.sld","walk.sld","movement.png"))
    idle.write_bytes(fixture(2,3,0xf800,1))
    walk.write_bytes(fixture(1,2,0x07e0,4))
    cmd=[sys.executable,preview,reader,idle,walk,out]
    p=subprocess.run(cmd,capture_output=True)
    assert p.returncode==0, p.stderr
    png=out.read_bytes()
    pos,seq,frames=8,0,[]
    assert png[:8]==b"\x89PNG\r\n\x1a\n"
    while pos<len(png):
        n,kind=struct.unpack_from(">I4s",png,pos)
        data=png[pos+8:pos+8+n]
        assert struct.unpack_from(">I",png,pos+8+n)[0]==binascii.crc32(kind+data)
        if kind==b"acTL": assert struct.unpack(">II",data)==(20,0)
        if kind in (b"fcTL",b"fdAT"):
            assert struct.unpack_from(">I",data)[0]==seq
            seq+=1
        if kind in (b"IDAT",b"fdAT"): frames.append(zlib.decompress(data if kind==b"IDAT" else data[4:]))
        pos+=12+n
    assert len(frames)==20
    def rgb(frame,x,y):
        at=y*(640*3+1)+1+x*3
        return tuple(frames[frame][at:at+3])
    # First/last red sprites and first green moving sprite align their different
    # hotspots to precisely the planned yellow ground markers.
    for frame,gx,gy,offset,rgb_value in [
        (0,292,231,(2,3),(255,0,0)),
        (1,304,237,(1,2),(0,255,0)),
        (19,318,322,(2,3),(255,0,0)),
    ]:
        assert rgb(frame,gx-offset[0],gy-offset[1])==rgb_value,(frame,gx,gy)
        assert rgb(frame,gx-5,gy)==(236,224,126)
    assert subprocess.run(cmd,capture_output=True).returncode!=0
    assert out.read_bytes()==png
