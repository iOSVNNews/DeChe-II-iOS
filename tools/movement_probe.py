#!/usr/bin/env python3
"""Local isometric movement smoke test. No game data shipped."""
import argparse
import binascii
import pathlib
import re
import struct
import subprocess
import zlib

WIDTH, HEIGHT = 640, 480
TILE_W, TILE_H = 26, 13
BASE = (318, 244)
PATH = ((3, 4), (7, 4), (7, 7))
MARK = (236, 224, 126)


def project(x, y):
    return round(BASE[0] + (x-y)*TILE_W), round(BASE[1] + (x+y-8)*TILE_H)


def timeline(steps=9):
    yield "idle", 0, *project(*PATH[0])
    for j, ((x0, y0), (x1, y1)) in enumerate(zip(PATH, PATH[1:])):
        for tick in range(1, steps+1):
            u=tick/steps
            yield "walk", j*steps+tick-1, *project(x0+(x1-x0)*u, y0+(y1-y0)*u)
    yield "idle", 0, *project(*PATH[-1])


def run(probe, *args):
    return subprocess.run([probe,*map(str,args)], capture_output=True, check=True, timeout=30).stdout


def load_clip(probe, path, first, count):
    rows=run(probe,"--frames",path).decode("ascii").splitlines()
    pattern=re.compile(r"frame=(\d+) id=\d+ width=(\d+) height=(\d+) hotspot_x=(-?\d+) hotspot_y=(-?\d+) layer_mask=\d+")
    clip=[]
    for i in range(first, first+count):
        if i>=len(rows) or not (m:=pattern.fullmatch(rows[i])):
            raise ValueError(f"No frame {i}")
        index,w,h,hx,hy=map(int,m.groups())
        if index!=i or not 1<=w<=1024 or not 1<=h<=1024:
            raise ValueError("Invalid preview size")
        data=run(probe,"--pam-shadow",i,path)
        header,sep,pixels=data.partition(b"ENDHDR\n")
        expected=(f"P7\nWIDTH {w}\nHEIGHT {h}\nDEPTH 4\nMAXVAL 255\nTUPLTYPE RGB_ALPHA\n").encode()
        if header!=expected or not sep or len(pixels)!=w*h*4:
            raise ValueError("Frame size mismatch")
        clip.append((w,h,hx,hy,pixels))
    return clip


def place(w, h, hx, hy, gx, gy):
    return gx-hx, gy-hy


def set_pixel(out,x,y,c):
    if 0<=x<WIDTH and 0<=y<HEIGHT:
        pos=(y*WIDTH+x)*3
        out[pos:pos+3]=bytes(c)


def background():
    out=bytearray(bytes((32,48,43))*WIDTH*HEIGHT)
    for row in range(11):
        for col in range(11):
            gx,gy=project(col,row)
            fill=(86,111,58) if (row+col)%2 else (93,119,63)
            for dy in range(-TILE_H,TILE_H+1):
                ex=TILE_W*(TILE_H-abs(dy))//TILE_H
                for dx in range(-ex,ex+1):
                    set_pixel(out,gx+dx,gy+dy,fill if abs(dx)<ex else (74,97,53))
    return out


def draw(base, sprite, gx, gy):
    out=base.copy()
    w,h,hx,hy,src=sprite
    x0,y0=place(w,h,hx,hy,gx,gy)
    for y in range(max(0,-y0), min(h,HEIGHT-y0)):
        for x in range(max(0,-x0), min(w,WIDTH-x0)):
            s=(y*w+x)*4
            a=src[s+3]
            if not a:
                continue
            off=((y+y0)*WIDTH+x+x0)*3
            for c in range(3):
                out[off+c]=(src[s+c]*a+out[off+c]*(255-a)+127)//255
    for dx,dy in ((-5,0),(5,0),(0,-5),(0,5)):
        set_pixel(out,gx+dx,gy+dy,MARK)
    return out


def chunk(f,kind,data):
    f.write(struct.pack(">I",len(data))+kind+data+struct.pack(">I",binascii.crc32(kind+data)))


def write_preview(dest, clips, scene):
    base=background()
    with pathlib.Path(dest).open("xb") as f:
        f.write(b"\x89PNG\r\n\x1a\n")
        chunk(f,b"IHDR",struct.pack(">IIBBBBB",WIDTH,HEIGHT,8,2,0,0,0))
        chunk(f,b"acTL",struct.pack(">II",len(scene),0))
        seq=0
        for i,(state,tick,gx,gy) in enumerate(scene):
            clip=clips[state]
            out=draw(base,clip[tick%len(clip)],gx,gy)
            dt=50 if state=="idle" else 10
            chunk(f,b"fcTL",struct.pack(">IIIIIHHBB",seq,WIDTH,HEIGHT,0,0,dt,100,0,0))
            seq+=1
            stride=WIDTH*3
            data=zlib.compress(b"".join(b"\0"+out[j:j+stride] for j in range(0,len(out),stride)),3)
            if i==0:
                chunk(f,b"IDAT",data)
            else:
                chunk(f,b"fdAT",struct.pack(">I",seq)+data)
                seq+=1
        chunk(f,b"IEND",b"")


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("probe"); p.add_argument("idle"); p.add_argument("walk"); p.add_argument("output")
    p.add_argument("--idle-frame",type=int,default=0)
    p.add_argument("--walk-start",type=int,default=0)
    p.add_argument("--walk-count",type=int,default=4)
    a=p.parse_args()
    if min(a.idle_frame,a.walk_start)<0 or not 1<=a.walk_count<=16:
        p.error("Invalid frame range")
    clips={"idle":load_clip(a.probe,a.idle,a.idle_frame,1),
           "walk":load_clip(a.probe,a.walk,a.walk_start,a.walk_count)}
    scene=list(timeline())
    write_preview(a.output, clips, scene)


if __name__=="__main__":
    main()
