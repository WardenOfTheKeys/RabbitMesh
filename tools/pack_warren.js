// Run from the RabbitMesh root. Needs Node 18+ and ImageMagick 6 or 7.
// Art is already packed in the distribution. No tool or PNG is needed at runtime.
'use strict';
const fs = require('node:fs');
const {spawnSync,execFileSync} = require('node:child_process');
const im = spawnSync('magick', ['-version']).status === 0 ? 'magick' : 'convert';
const parts = [];
function read(name, rect, size, filter) {
  const raw = execFileSync(im,['art/warren/'+name+'.png','-crop',rect,'+repage',
    '-filter',filter,'-resize',size+'!', '-depth','8','RGBA:-']);
  const out = [];
  for(let i = 0; i < raw.length; i += 4) out.push([...raw.subarray(i,i+4)]);
  return out;
}
function rgb(c) { return [c>>>16,c>>>8&255,c&255]; }
function rgb565([r,g,b]) {
  const n = ((r&248)<<8)|((g&252)<<3)|(b>>3);
  return n === 0xffff ? 0xfffe : n;
}
function dist(a,b) {
  return (a[0]-b[0])**2 + 1.2*(a[1]-b[1])**2 + (a[2]-b[2])**2;
}
function near(pixel, palette, from=0) {
  let best=from,d=Infinity;
  for (let i=from; i<palette.length; i++) {
    const v=dist(pixel,palette[i]);
    if(v<d){best=i;d=v;}
  }
  return best;
}
// Deterministic farthest-point seeds preserve pinpoints of light, then Lloyd refinement.
function quant(pixels,n) {
  const pal = [pixels[0].slice(0,3)];
  const ds = pixels.map(()=>Infinity);
  while(pal.length<n) {
    let best=0;
    for(let i=0; i<pixels.length; ++i) {
      ds[i] = Math.min(ds[i],dist(pixels[i],pal[pal.length-1]));
      if(ds[i]>ds[best]) best=i;
    }
    pal.push(pixels[best].slice(0,3));
  }
  for(let k=0;k<9;k++){
    const sums=pal.map(()=>[0,0,0,0]);
    for (const p of pixels) {
      const s=sums[near(p,pal)];
      for(let c=0;c<3;c++) s[c]+=p[c];
      ++s[3];
    }
    sums.forEach((s,i)=>{ if(s[3]) pal[i]=s.slice(0,3).map(x=>Math.round(x/s[3])); });
  }
  return pal;
}
// 5 bits for color, 3 for run length, one extra byte for runs of 8 or more.
// No runs cross a row, so even long repeats can be read one line at a time.
function pack(data,w) {
  const out=[];
  for(let i=0;i<data.length;) {
    let n=1;
    while ((i+n)%w && data[i+n]===data[i]) ++n;
    out.push((Math.min(n-1,7)<<5)|data[i]);
    if(n>7) out.push(n-8);
    i+=n;
  }
  return out;
}
let bytes=0;
function put(type,name,data) {
  const w=type==='uint8_t'?1:2;
  bytes+=w*data.length;
  parts.push('static const '+type+' '+name+'[] = {');
  for(let i=0;i<data.length;i+=20) parts.push('  '+data.slice(i,i+20).map(d=>'0x'+d.toString(16).padStart(2*w,'0')).join(',')+',');
  parts.push('};');
}
parts.push('// Generated with node tools/pack_warren.js. Include only in the Warren view.',
 '#pragma once', '#include <stdint.h>', 'namespace warrenart {',
 'constexpr int SW=160, SH=100, RW=88, RH=182;');
const base = [
  0x000000,0x060309,0x130b18,0x111422,0x271b30,0x402844,0x5d4c6b,0x6f617f,
  0xa994b7,0xc5b1ce,0xeddfea,0xfff8ff,0xd493ac,0xb14479,0x31f6f0,0xffbe42,
  0x301333,0x4a1b4c,0x641f68,0x8f408b,0xa330bf,0xbb41e2,0xcc64e2,0x41234b
].map(rgb);
const sprite=read('rabbit','610x1466+201+16','88x182','point');
if(sprite.length!==88*182) throw new Error('Unexpected rabbit dimensions');
const indices=sprite.map(p=>p[3]<120?0:near(p,base,1));
put('uint8_t','rabbit',pack(indices,88));
// The masks for cloth, piping and visor live in the palette. The inks, face,
// ears, radio, gloves, boot leather and tail keep their original colors.
const style=[
 // visor   cloth, shadow to highlight                     piping           pants
 [0x29fdf5,0x271539,0x482054,0x722d79,0x894a9c,0xa53ad3,0xd544ef,0xda88ff,0x492b5d],
 [0xff394e,0x210f20,0x39172c,0x8e233f,0x6d3a55,0xc0223b,0xff3b4a,0xff6e64,0x4c2a42],
 [0x43eaff,0x102047,0x163862,0x265589,0x3961a3,0x2588ed,0x42b8ff,0x95e8ff,0x283f73],
 [0xffa32b,0x291341,0x462061,0x7c3386,0x944ca4,0xe96924,0xff8b20,0xffbf46,0x462a5c],
 [0xffc14c,0x381826,0x763625,0xa75532,0x815047,0xe68236,0xffb13e,0xffde8a,0x523039],
 [0x5fffdb,0x102734,0x125348,0x278866,0x407679,0xb73250,0xff4852,0xffedcd,0x273e50],
 [0xffe161,0x201632,0x402755,0x67448f,0x815889,0xc77e30,0xffcb47,0xffeea6,0x4a356a],
 [0x71ffcf,0x322450,0x665093,0x9367be,0x9a6faa,0xf083cd,0xffaceb,0xffdec1,0x593b73],
 [0xff4657,0x131a39,0x233e75,0x3860aa,0x435395,0xd3344c,0xff3d55,0xfef3ec,0x29345d]
];
const skins=style.flatMap(d=>{
  const p=base.map(rgb565);
  p[14]=rgb565(rgb(d[0]));
  for(let i=1;i<9;i++)p[i+15]=rgb565(rgb(d[i]));
  return p;
});
put('uint16_t','colors',skins);
parts.push('constexpr int stride='+base.length+';');
const palettes=[];
for(let i=0;i<9;i++) {
  const x=[0,529,1058][i%3],y=[0,331,661][Math.floor(i/3)];
  // Exclude the shared tile edges of the 1586 x 992 contact sheet.
  const px=read('scenes','524x326+'+(x+2)+'+'+(y+2),'160x100','Triangle');
  if(px.length!==160*100) throw new Error('Unexpected tile size');
  const pal=quant(px,32);
  palettes.push(...pal.map(rgb565));
  put('uint8_t','s'+i,pack(px.map(p=>near(p,pal)),160));
}
put('uint16_t','scenery',palettes);
parts.push('static const uint8_t* const scenes[]={s0,s1,s2,s3,s4,s5,s6,s7,s8};',
 '} // namespace warrenart','');
fs.writeFileSync('src/warren_art.h',parts.join('\n'));
console.log('Artwork bytes (no pointer table): '+bytes);


// Celebration sprites. Crop each object, preserving signed-off anchors. Index
// zero is transparent, so the seam in the gift and each egg half can open.
parts.length=0;
bytes=0;
parts.push('// Generated from art/warren/celebrations.png with node tools/pack_warren.js.',
  '#pragma once','#include <stdint.h>','namespace warrenprops {',
  'struct Sprite { int w,h; const uint8_t* pixels; const uint16_t* colors; };');
const objects=[
  ['ghost',31,40,370,347,46,43],['pumpkin',438,37,370,346,58,54],
  ['turkey',849,14,395,382,66,63],['present',40,431,350,377,58,62],
  ['snowpal',439,417,363,418,49,56],['egg',881,446,319,365,50,58],
  ['chick',24,846,382,394,42,43],['rocket',520,846,207,395,27,52],
  ['cake',833,890,409,321,76,59]
];
for(const [name,x,y,rw,rh,w,h] of objects) {
  const px=read('celebrations',rw+'x'+rh+'+'+x+'+'+y,w+'x'+h,'Box');
  const pal=quant(px.filter(p=>p[3]>=130),23);
  if(px.length!==w*h || pal.length!==23)throw new Error(name);
  const pix=px.map(p=>p[3]<130?0:1+near(p,pal));
  put('uint8_t',name+'Rle',pack(pix,w));
  put('uint16_t',name+'Palette',[0,...pal.map(rgb565)]);
  parts.push('static const Sprite '+name+'={'+w+','+h+','+name+'Rle,'+name+'Palette};');
}
parts.push('} // namespace warrenprops','');
fs.writeFileSync('src/warren_props.h',parts.join('\n'));
console.log('Extra celebration art bytes (excluding descriptors): '+bytes);
