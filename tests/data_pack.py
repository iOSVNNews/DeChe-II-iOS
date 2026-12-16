import pathlib,struct,subprocess,sys,tempfile
node,builder,decoder=sys.argv[1:]
def clip(n):
    layer=struct.pack('<4HBBH',0,0,4,4,0,0,1)+b'\0\1'+struct.pack('<HHI',0xf800,0x001f,0)
    frame=struct.pack('<HHhhBBH',4,4,2,2,1,0,0)+struct.pack('<I',4+len(layer))+layer+b'\0'*((-len(layer))%4)
    return struct.pack('<4s4HI',b'SLDX',4,n,0,16,0)+frame*n
with tempfile.TemporaryDirectory() as d:
    p=pathlib.Path(d)
    m=p/'grid.d2g'; m.write_bytes(b'D2G1'+struct.pack('<HH',12,8)+b'\1'*96)
    a=p/'u_arc_rattanarcher_idleA_x1.sld';a.write_bytes(clip(960))
    b=p/'u_arc_rattanarcher_walkA_x1.sld';b.write_bytes(clip(480))
    o=p/'sample.d2p'
    mk=lambda:subprocess.run([node,builder,str(m),str(a),str(b),str(o)],capture_output=True)
    assert mk().returncode==0
    assert mk().returncode!=0 # refuse overwrite
    data=o.read_bytes()
    run=lambda:subprocess.run([decoder,str(o)],capture_output=True)
    yes=run();assert yes.returncode==0 and yes.stdout==b'12 8 60 60\n',yes
    mutations=[data[:15],data[:-1],data+b'\0',b'ERR1'+data[4:],data[:4]+b'\xff'*4+data[8:],
        data[:24]+b'\2'+data[25:],data[:120]+b'BAD!'+data[124:],
        data[:120+16+12]+b'\x03\0\0\0'+data[120+16+16:]]
    for wrong in mutations:
        o.write_bytes(wrong);assert run().returncode==1
    o.unlink();a.write_bytes(a.read_bytes()[:100]);assert mk().returncode==0
    assert run().returncode==1 # plausible header, incomplete pixel data
