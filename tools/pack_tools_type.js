// Rebuild the pre-rasterised labels. Node, ImageMagick 7 and Inter (see Tools-OFL.txt).
// node tools/pack_tools_type.js /absolute/path/to/Inter > src/deck_type.h
const run=require('child_process').execFileSync, root=process.argv[2];
if(!root)throw Error("Pass the Inter font directory");
console.log('#pragma once\n#include <stdint.h>\n// Inter, SIL OFL 1.1. Packed 4-bit masks for the 320x240 Tools display.\nnamespace rmtools {');
let pixels=[], metrics=[];
for(let [size,style] of [[10,'700Bold'],[11,'400Regular'],[14,'700Bold'],[20,'700Bold'],[28,'700Bold']]){
 const args=['-size','40x40','xc:black','-font',root+'/Inter_'+style+'.ttf','-pointsize',''+size,'-fill','white'];
 const glyphs=[];
 for(let i=32;i<=126;i++){
  let ch=String.fromCharCode(i); if(size===28&&!/[0-9+%.\-]/.test(ch)) ch=' ';
  if(size===20 && !/[0-9+.a-zA-Z%\-]/.test(ch))ch=' ';
  if(ch===' '){glyphs.push([0,0,0,0]);continue;}
  let b=run('magick',[...args,'-annotate','+5+31',ch==='\\'?'\\\\':ch,'-depth','8','gray:-']);
  let x0=40,y0=40,x1=-1,y1=-1;
  for(let y=0;y<40;y++)for(let x=0;x<40;x++)if(b[40*y+x]>22){x0=Math.min(x0,x);x1=Math.max(x1,x);y0=Math.min(y0,y);y1=Math.max(y1,y)}
  if(x1<x0||y1<y0||x1===39||y1===39)throw Error(ch+' clipped '+[x0,x1,y0,y1]);
  let offset=pixels.length;
  for(let y=y0;y<=y1;y++)for(let x=x0;x<=x1;x++)pixels.push(Math.round(b[40*y+x]/17));
  if(pixels.length%2)pixels.push(0);
  glyphs.push([offset/2,x1+1-x0,y1+1-y0,y0]);
 }
 let yH=glyphs[(size===28?48:72)-32][3];
 console.error(size,yH,glyphs[16],glyphs[33], 'g',glyphs[71],'img bytes',pixels.length/2);
 metrics.push(...glyphs.map(([o,w,h,y])=>[o,w,h,h?y-yH:0]));
}
if(pixels.length/2>=65536)throw Error("mask offset overflow");
console.log('struct Glyph { uint16_t off; uint8_t w,h; int8_t dy; };\ninline const Glyph& glyph(int f, unsigned char c) {\n static const Glyph glyphs[] = {');
for(let i=0;i<metrics.length;i+=8)console.log(' '+metrics.slice(i,i+8).map(a=>'{'+a.join(',')+'},').join(''));
console.log(" }; return glyphs[95*f+((c>=32 && c<=126)?c-32:'?'-32)];\n}\ninline const uint8_t* masks() {\n static const uint8_t data[]={");
const data=[];for(let i=0;i<pixels.length;i+=2)data.push(pixels[i]<<4|pixels[i+1]);
for(let j=0;j<data.length;j+=36)console.log('  '+data.slice(j,j+36).join(',')+',');
console.log(" }; return data;\n}\n}");
