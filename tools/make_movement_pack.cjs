'use strict';
const fs = require('node:fs');
const path = require('node:path');
const crypto = require('node:crypto');
const maxClip = 8 * 1024 * 1024;
const maxGrid = 8 + 512 * 512;
function readBounded(file, cap) {
  const original=fs.lstatSync(file);
  if (!original.isFile() || original.size > cap) throw new Error('Tệp không hợp lệ hoặc quá giới hạn: '+path.basename(file));
  const fd=fs.openSync(file,'r');
  try {
    const st=fs.fstatSync(fd);
    if (!st.isFile() || st.size !== original.size) throw new Error('Tệp thay đổi trong lúc đọc');
    const b=Buffer.alloc(st.size);
    let at=0;
    while (at<b.length) {
      const n=fs.readSync(fd,b,at,b.length-at,at);
      if (!n) throw new Error('Tệp bị cắt ngắn');
      at+=n;
    }
    if (fs.fstatSync(fd).size!==st.size) throw new Error('Tệp thay đổi trong lúc đọc');
    return b;
  } finally { fs.closeSync(fd); }
}
function mapFile(file) {
  const b=readBounded(file,maxGrid);
  if (b.length<8 || b.toString('ascii',0,4)!=='D2G1') throw new Error('Thiếu D2G1');
  const w=b.readUInt16LE(4), h=b.readUInt16LE(6), mask=b.subarray(8);
  if(!w||!h||w>512||h>512||mask.length!==w*h||mask.some(v=>v>1)||!mask.includes(1))
    throw new Error('Mặt nạ D2G1 không hợp lệ');
  return b;
}
function sprite(file,walking) {
  if(path.basename(file).toLowerCase()!==('u_arc_rattanarcher_'+(walking?'walka':'idlea')+'_x1.sld'))
    throw new Error('Bản thử chỉ nhận đúng clip cung mây x1');
  const b=readBounded(file,maxClip);
  const minFrames=walking?449:897;
  if(b.length<14||b.toString('ascii',0,4)!=='SLDX'||b.readUInt16LE(4)!==4||b.readUInt16LE(6)<minFrames)
    throw new Error('Header hoặc số khung SLDX không đúng');
  return b;
}
function main(args) {
  if(args.length!==4) throw new Error('Cách dùng: node make_movement_pack.cjs MAP.d2g IDLE.sld WALK.sld OUTPUT.d2p');
  const [map,idle,walk,dest]=args;
  const data=[mapFile(map),sprite(idle,false),sprite(walk,true)];
  const header=Buffer.alloc(16);header.write('D2P1');
  data.forEach((b,i)=>header.writeUInt32LE(b.length,4+i*4));
  const bytes=Buffer.concat([header,...data]);
  fs.writeFileSync(dest,bytes,{flag:'wx'});
  console.log(JSON.stringify({schema:'D2P1',name:path.basename(dest),bytes:bytes.length,sha256:crypto.createHash('sha256').update(bytes).digest('hex')}));
}
if(require.main===module) try {main(process.argv.slice(2));}
catch(e) { console.error(e.message); process.exitCode=1; }
