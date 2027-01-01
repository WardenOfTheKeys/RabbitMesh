// RabbitMesh Tools • shared 320x240 display primitives. No storage, input or radio access.
#pragma once
#include "deck_draw.h"
#if defined(RABBITMESH) && RABBITMESH && ((defined(INW_TDECK) && INW_TDECK) || (defined(INW_M9) && INW_M9) || defined(RM_TOOLS_PREVIEW)) && SCREEN_W == 320 && SCREEN_H == 240 && !defined(RM_CLASSIC_TOOLS)
#define RM_TOOLS_UI 1
#else
#define RM_TOOLS_UI 0
#endif
#if RM_TOOLS_UI
#include "deck_type.h"
namespace rmtools {
#if defined(INW_M9) && INW_M9
constexpr bool keypad=true;
#else
constexpr bool keypad=false;
#endif
using deckdraw::rgb565;
using deckdraw::mix;
using C = uint16_t;
constexpr C white=rgb565(0xf8f8ff), fog=rgb565(0xbcbdd9), mint=rgb565(0x55f6cb);
constexpr C lilac=rgb565(0xcb9aff), coral=rgb565(0xff738d), gold=rgb565(0xffc65a);
constexpr C blue=rgb565(0x72bfff), turquoise=rgb565(0x40eaff), rose=rgb565(0xff89da);
inline int lo(int a,int b){return a<b?a:b;}
inline int hi(int a,int b){return a>b?a:b;}
inline int bound(int v,int low,int high){return lo(high,hi(low,v));}
struct Ink {
  C bg,card,line,accent,active,bar;
  explicit Ink(const Theme& t) {
    bg=t.bg;
    const int id=rabbitScene(t.scene)?t.scene-SCENE_NEONRABBIT:0;
    static constexpr C surfaces[]={
      rgb565(0x211b3f),rgb565(0x331320),rgb565(0x102441),
      rgb565(0x2a1740),rgb565(0x351f1d),rgb565(0x0b2b29),
      rgb565(0x27203c),rgb565(0x30203d),rgb565(0x172442)
    };
    card=mix(surfaces[id],t.panel,.22f);
    line=mix(card,white,.20f);
    accent=mix(t.green,white,.14f);
    active=mix(card,accent,.13f);
    bar=mix(t.panel,card,.42f);
  }
};
// Compact motion stays in the unoccupied edges of both banners.
template<class G> inline void compactMotion(G&g,int id,uint32_t tick,int y,int h,int x,int w) {
  static constexpr C light[]={lilac,coral,turquoise,gold,rgb565(0xff9e45),white,gold,rose,blue};
  for(int k=0;k<8;k++){
    int a=(k*29+tick*(id==2?3:id==0?0:1))%(w-5);
    int b=(k*17+tick*(id==0?5:id==1||id==2?0:k%2+1))%(h-6);
    C c=light[id];
    if(id==0) g.drawFastVLine(x+a,y+b,4,c);
    else if(id==1||id==2){
      if(id==1){ a=k*13%(w-6); b=(k*9)% (h-6); }
      if(id==2 || (tick+k)%8<4)g.fillRect(x+a,y+b,id==2?4:3,2,(tick+k)%8==0?white:c);
    } else if(id==6||id==8||id==3){
      if((tick+k*3)%5<3){
        g.drawFastVLine(x+a+1,y+b,3,c);
        g.drawFastHLine(x+a,y+b+1,3,id==8 && k%2?coral:c);
      }
    } else {
      g.fillRect(x+a,y+b,2,2,c);
      if(id!=5)g.fillRect(x+a+2,y+b+1,2,1,id==7?white:gold);
    }
  }
}
enum Type { Tag, Text, Head, Value, Big };
inline int cap(int f){return f==Big?21:f==Value?14:f==Head?11:8;}
inline int advance(int f,char ch){
  if(ch==' ') return f<=Text?4:f==Head?5:6;
  return glyph(f,ch).w+1;
}
inline int length(int f,const char*s){
  int w=0;
  for(;*s;s++)w+=advance(f,*s);
  return w?w-1:0;
}
inline int fitting(int f,const char*s,int space){
  while(f>Text && length(f,s)>space)--f;
  return f;
}
enum Align { Left, Centre, Right };
template<class G> inline void type(G& g,int x,int y,int width,int f,const char*s,C ink,C back,Align how=Left){
  if(!s || !*s || width<2)return;
  const int size=length(f,s);
  const bool cut=size>width;
  const int end=x+width;
  if(!cut && how!=Left) x+=(width-size)/(how==Right?1:2);
  C colors[16];
  for(int k=0;k<16;k++)colors[k]=mix(back,ink,(f==Text?lo(15,(k*5+2)/4):k)/15.f);
  const int stop=end-(cut?6:0);
  while(*s){
    const Glyph&a=glyph(f,*s);
    if(x+a.w>stop)break;
    const auto* data=masks()+a.off;
    for(int j=0,k=0;j<a.h;j++)for(int i=0;i<a.w;i++,k++){
      int a4=k&1 ? data[k>>1]&15 : data[k>>1]>>4;
      if(a4)g.drawPixel(x+i,y+a.dy+j,colors[a4]);
    }
    x+=advance(f,*s++);
  }
  if(cut && width>=6) for(int i=0;i<3;i++)g.drawPixel(end-5+i*2,y+cap(f)-1,ink);
}
template<class G> inline void box(G& g,int x,int y,int w,int h,C c){
  g.fillRect(x+3,y,w-6,h,c);
  g.fillRect(x+1,y+1,2,h-2,c);g.fillRect(x+w-3,y+1,2,h-2,c);
  g.fillRect(x,y+3,1,h-6,c);g.fillRect(x+w-1,y+3,1,h-6,c);
}
template<class G> inline void panel(G& g,int x,int y,int w,int h,C rim,C bg,bool focus=false){
  box(g,x,y,w,h,rim);
  int d=focus?2:1; box(g,x+d,y+d,w-2*d,h-2*d,bg);
}
enum Mark { Drive, Watch, Wifi, Mesh, Radio, Fox, Back, Apps, Alert, Tooth, Cam, Disk, TagMark, Signal, Drone, Pin, Shield, Timer, Mic };
template<class G> inline void mark(G& g,int x,int y,int m,C c,C base){
  auto rect=[&](int i,int j,int w,int h){g.fillRect(x+i,y+j,w,h,c);};
  auto line=[&](int a,int b,int d,int e){g.drawLine(x+a,y+b,x+d,y+e,c);};
  auto dot=[&](int a,int b,int r){g.fillCircle(x+a,y+b,r,c);};
  auto loop=[&](int a,int b,int r){g.drawCircle(x+a,y+b,r,c);};
  switch(m){
    case Drive:
      loop(7,7,6); loop(7,7,5); dot(7,7,2); rect(2,5,11,2);rect(6,7,3,5);break;
    case Watch:
      for(int i=0;i<=1;i++){
        line(0,7+i,4,3+i);line(10,3+i,14,7+i);line(0,7-i,4,11-i);line(10,11-i,14,7-i);
      }
      rect(4,3,7,1);rect(4,11,7,1);dot(7,7,2);break;
    case Wifi:
      for(int i=0;i<=1;i++){line(0,5+i,4,2+i);line(10,2+i,14,5+i);line(3,8+i,6,6+i);line(8,6+i,11,8+i);}
      rect(4,2,7,2);rect(6,6,3,2);dot(7,12,1);rect(6,11,3,1);break;
    case Mesh:
      line(2,11,7,2);line(3,11,8,2);line(7,2,12,11);line(6,2,11,11);rect(2,10,10,2);
      dot(7,2,2);dot(2,11,2);dot(12,11,2);break;
    case Radio:
      for(int i=0;i<=1;i++){
        line(0,8+i,3,8+i);line(3,8+i,5,1+i);line(5,1+i,8,12+i);
        line(8,12+i,11,5+i);line(11,5+i,12,8+i);line(12,8+i,14,8+i);
      } break;
    case Fox:
      loop(7,7,5);rect(6,0,2,4);rect(6,11,2,4);rect(0,6,4,2);rect(11,6,4,2);dot(7,7,1);break;
    case Back:
      for(int j=0;j<=2;j++){line(3+j,7,9+j,1);line(3+j,7,9+j,13);} break;
    case Apps:
      for(int k=0;k<4;k++)rect(1+8*(k%2),1+8*(k/2),5,5);break;
    case Alert:
      g.fillTriangle(x+7,y,x,y+13,x+14,y+13,c);
      g.fillRect(x+6,y+5,3,4,base);g.fillRect(x+6,y+10,3,2,base);break;
    case Tooth:
      rect(6,0,2,15);
      for(int i=0;i<2;i++){line(7,i,11,4+i);line(11,4+i,2,11+i);line(7,14-i,11,10-i);line(11,10-i,2,3-i);}break;
    case Cam:
      rect(0,3,10,9);g.fillTriangle(x+8,y+7,x+14,y+3,x+14,y+11,c);g.fillRect(x+2,y+5,5,2,base);break;
    case Disk:
      rect(1,1,13,13);g.fillRect(x+4,y+1,6,4,base);g.fillRect(x+4,y+8,7,5,base);rect(5,9,5,1);break;
    case TagMark:
      loop(7,7,6);dot(7,7,3);break;
    case Signal:
      for(int j=0;j<4;j++)rect(1+j*4,10-j*3,2,3+j*3);
      break;
    case Mic:                                        // a sound sensor: a microphone on a stand
      g.fillRoundRect(x+5,y,6,9,3,c); g.drawFastVLine(x+2,y+5,4,c); g.drawFastVLine(x+13,y+5,4,c);
      g.drawFastHLine(x+3,y+10,10,c); g.drawFastVLine(x+8,y+11,3,c); g.drawFastHLine(x+5,y+14,7,c);
      break;
    case Drone:
      line(2,2,12,12);line(2,12,12,2);dot(7,7,2);loop(2,2,2);loop(12,2,2);loop(2,12,2);loop(12,12,2);break;
    case Pin:
      dot(7,5,5);g.fillTriangle(x+3,y+8,x+7,y+14,x+11,y+8,c);g.fillCircle(x+7,y+5,2,base);break;
    case Shield:
      line(1,3,7,1);line(7,1,13,3);line(1,3,2,9);line(13,3,12,9);line(2,9,7,14);line(12,9,7,14);
      rect(6,5,3,5);break;
    case Timer:
      loop(7,8,5);rect(5,0,5,2);rect(7,5,1,4);rect(7,8,3,1);break;
  }
}
template<class G> inline void bars(G&g,int x,int y,int val,C ink,C back){
  int n=val>=-55?4:val>=-70?3:val>=-85?2:1;
  for(int j=0;j<4;j++)g.fillRect(x+4*j,y+9-3*j,3,3+3*j,j<n?ink:mix(back,fog,.22f));
}
template<class G> inline void title(G& g,const Ink& p,const char* name,int icon,C ic,const char* state,C sc){
  g.fillRect(0,18,320,222,p.bg);
  g.fillRect(0,18,320,23,p.bar);
  g.drawFastHLine(0,41,320,p.line);
  if(!keypad)mark(g,6,22,Back,p.accent,p.bar);
  mark(g,keypad?8:29,22,icon,ic,p.bar);
  type(g,keypad?30:51,24,128,Head,name,white,p.bar);
  type(g,keypad?159:180,26,keypad?153:132,Tag,state,sc,p.bar,Right);
}
template<class G> inline void chip(G& g,int x,int y,int w,const char* s,C accent,C back){
  C fill=mix(back,accent,.14f);
  box(g,x,y,w,16,fill);
  type(g,x+3,y+4,w-6,Tag,s,accent,fill,Centre);
}
template<class G> inline void number(G& g,int x,int y,int width,const char* value,C ink,C bg,int maxFont=Value){
  int f=fitting(maxFont,value,width);
  type(g,x,y+(cap(maxFont)-cap(f))/2,width,f,value,ink,bg);
}
template<class G> inline void rail(G& g,int x,int y,int w,int h,C color,C bg,uint32_t part,uint32_t total){
  g.fillRect(x,y,w,h,bg);
  int n=total?int(uint64_t(part>total?total:part)*w/total):0;
  if(n>0)g.fillRect(x,y,n,h,color);
}
// The mesh tools' icons, one colour each: 0 antenna, 1 repeater, 2 roll call, 3 carrot.
template<class G> inline void toolIcon(G&g,int x,int y,int which,C c){
  static constexpr uint16_t glyphs[4][16]={
    {0x0018,0x003c,0x003c,0x0018,0x1818,0x3c18,0x3c18,0x1818,0x1818,0x1818,0x3ffc,0x6006,0x6cf6,0x6006,0x3ffc,0},
    {0x1008,0x2424,0x4992,0x8991,0x9999,0x4812,0x2424,0x1188,0x03c0,0x0240,0x0660,0x05a0,0x0ff0,0x0810,0x1818,0},
    {0x0000,0x0660,0x0660,0x07e0,0x6ff6,0xf99f,0xfffF,0x67e6,0x0000,0xf3cf,0xe7e7,0xeff7,0x1ff8,0x1ff8,0x0000,0},
    {0x0006,0x002e,0x003c,0x001f,0x03e6,0x07e0,0x0cf0,0x1ff0,0x3fe0,0x36c0,0x7f80,0x7e00,0xfc00,0xf000,0xc000,0}
  };
  if(which<0||which>3)return;
  for(int j=0;j<16;++j)for(int i=0;i<16;++i)if(glyphs[which][j]&(0x8000>>i))g.drawPixel(x+i,y+j,c);
}
} // namespace rmtools
#endif
