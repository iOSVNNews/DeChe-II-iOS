import pathlib
import struct
import subprocess
import sys
import tempfile

with tempfile.TemporaryDirectory() as d:
    f=pathlib.Path(d)/"map.d2g"
    def payload(w,h,cells):
        return struct.pack("<4sHH",b"D2G1",w,h)+bytes(cells)
    def run(data,args):
        f.write_bytes(data)
        return subprocess.run([sys.argv[1],str(f),*map(str,args)],capture_output=True,text=True)
    grid=payload(3,2,[1,0,1,1,1,1])
    p=run(grid,[0,0,2,0])
    assert p.returncode==0 and p.stdout.splitlines()==["0,0","0,1","1,1","2,1","2,0"],p
    assert run(grid,[0,0,1,0]).returncode==1
    assert run(grid,[-1,0,2,0]).returncode==1
    assert run(grid,[0,0,2,0,1]).returncode==3
    assert run(grid,[0,0,0,0,0]).returncode==3
    p=run(grid,[0,0,0,0,1])
    assert p.returncode==0 and p.stdout.strip()=="0,0"
    assert run(payload(3,2,[1,0,1,1,0,1]),[0,0,2,0]).returncode==1
    assert run(payload(2,2,[1,0,0,1]),[0,0,1,1]).returncode==1
    for bad in (grid[:-1],grid+b"\0",payload(0,1,[]),payload(513,1,[]),payload(1,1,[2]),b"GIF8"+grid[4:]):
        assert run(bad,[0,0,0,0]).returncode==2
    wide=240
    p=run(payload(wide,wide,[1]*(wide*wide)),[0,0,239,239])
    assert p.returncode==0 and len(p.stdout.splitlines())==479
