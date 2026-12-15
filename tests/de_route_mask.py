import importlib.util
import pathlib
import struct
import subprocess
import sys
import tempfile
from types import SimpleNamespace as Obj
import zipfile
import zlib

script,route = sys.argv[1:]
s=importlib.util.spec_from_file_location("de_route_mask",script)
probe=importlib.util.module_from_spec(s)
s.loader.exec_module(probe)

def deflate(b):
    c=zlib.compressobj(wbits=-15)
    return c.compress(b)+c.flush()

def invalid(fn):
    try:
        fn()
    except (ValueError,zlib.error):
        return
    raise AssertionError("Input was accepted")

data=deflate(b"VER 8.9"+b"A"*1000)
assert probe.raw_deflate(data,2000).startswith(b"VER 8.9")
for bad in (data[:-1], data+b"junk"):
    invalid(lambda:probe.raw_deflate(bad,2000))
invalid(lambda:probe.raw_deflate(data,100))

unit=Obj(id=1,terrain_restriction=0)
dat=Obj(civs=[Obj(name="Vietnamese",units=[None,unit])],
        terrain_restrictions=[Obj(passable_buildable_dmg_multiplier=[1.0,0.0])])
costs,num=probe.get_costs(dat,"vietnamese",1)
assert num==0 and costs==[1,0]
invalid(lambda:probe.get_costs(dat,"Vietnamese",0))

def fake(cost_ids):
    return Obj(map_width=3,map_height=2,terrain=cost_ids,
               get_tile=lambda x,y:Obj(x=x,y=y,terrain_id=cost_ids[y*3+x]))
mask=probe.build_mask(fake([0,1,0,0,0,0]),costs)
assert mask==struct.pack("<4sHH6B",b"D2G1",3,2,1,0,1,1,1,1)
invalid(lambda:probe.build_mask(fake([0,2,0,0,0,0]),costs))
invalid(lambda:probe.build_mask(fake([0,1,0,0,0,0]),[float("nan"),0]))
with tempfile.TemporaryDirectory() as d:
    base=pathlib.Path(d)
    p=base/"map.d2g";p.write_bytes(mask)
    route=subprocess.run([route,str(p),"0","0","2","0"],capture_output=True,text=True,check=True)
    assert route.stdout.splitlines()==["0,0","0,1","1,1","2,1","2,0"]
    z=base/"data.zip"
    with zipfile.ZipFile(z,"w") as f:
        f.writestr(probe.DAT_MEMBER,data)
    assert probe.read_dat(z)==probe.raw_deflate(data,2000)
    with zipfile.ZipFile(z,"w") as f:
        f.writestr("other.dat",data)
    invalid(lambda:probe.read_dat(z))
