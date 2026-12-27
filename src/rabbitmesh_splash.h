// Implementation. Include once in the same translation unit as the companion.
// The logo is drawn in scanlines over the original packed RGB565 art.
#pragma once
#include "rabbitmesh_startup.h"
#if RM_THEMED_BOOT
#include "warren_companion.h"
#include "holiday_core.h"

namespace rmstart {
namespace {
using warrencompanion::rgb;
using warrencompanion::run;
using warrencompanion::swap16;
constexpr uint16_t black=rgb(0x090419), pearl=rgb(0xfffbff);
uint16_t glass=rgb(0x2ffdf8); // Screen snapshot, changed only when painting the still.

// A custom nine-row, sloped pixel wordmark. Each letter is a packed scan mask.
struct Letter { uint8_t width; uint16_t rows[9]; };
constexpr Letter rr={7,{126,127,99,99,127,124,110,103,99}};
constexpr Letter aa={7,{28,62,119,99,99,127,127,99,99}};
constexpr Letter bb={7,{126,127,99,99,126,99,99,127,126}};
constexpr Letter ii={2,{3,3,3,3,3,3,3,3,3}};
constexpr Letter tt={8,{255,255,24,24,24,24,24,24,24}};
constexpr Letter mm={10,{771,903,975,1023,891,819,771,771,771}};
constexpr Letter ee={7,{127,127,96,96,126,96,96,127,127}};
constexpr Letter ss={7,{63,127,96,124,62,31,3,127,126}};
constexpr Letter hh={7,{99,99,99,99,127,127,99,99,99}};
constexpr const Letter* first[]={&rr,&aa,&bb,&bb,&ii,&tt};
constexpr const Letter* last[]={&mm,&ee,&ss,&hh};
static uint16_t blend(uint16_t a,uint16_t b,int n) {
  // n/8 of b, with separate channels. All fills are solid, no smoothing.
  const int d=8-n;
  return (uint16_t)((((a&0xf81f)*d+(b&0xf81f)*n)>>3 & 0xf81f) |
                    (((a&0x07e0)*d+(b&0x07e0)*n)>>3 & 0x07e0));
}
static void span(uint16_t* row,int x,int n,uint16_t c) {
  const uint16_t p=swap16(c);
  while(n--)row[x++]=p;
}
static void word(uint16_t* row,int y,bool second,int pass,uint16_t color) {
  const Letter* const* letters=second?last:first;
  const int h=second?45:36;
  const int dy=y-(second?111:70);
  // Three passes give the letter face a solid keyline and a shallow extrusion.
  const int radius=pass==0?3:0, lift=pass==0?5:pass==1?4:0;
  if(dy < -radius || dy >= h+radius+lift)return;
  const int from=dy-radius-lift<0?0:dy-radius-lift;
  const int end=dy+radius>=h?h-1:dy+radius;
  const int sx=second?5:4;
  const uint16_t face=pass<2?color:
    dy<2?blend(color,pearl,5):dy>=h-3?blend(color,black,2):
    dy>=h/2?blend(color,black,1):color;
  for(int j=from;j<=end;) {
    const int k=j/sx;
    int x=(second?119:122)+(h-1-j)/4;
    for(int i=0;i<(second?4:6);i++){
      const Letter& a=*letters[i];
      const int bits=a.rows[k];
      for(int b=0;b<a.width;){
        int bit=1<<(a.width-b-1);
        if(!(bits&bit)){b++;continue;}
        int begin=b++;
        while(b<a.width && (bits & (bit>>=1)))b++;
        span(row,x+begin*sx-radius,(b-begin)*sx+2*radius,face);
      }
      x+=(a.width+1)*sx;
    }
    // Next point at which slope or pattern can change.
    int next=j+1;
    while(next<=end && next/sx==k && (h-1-next)/4==(h-1-j)/4)++next;
    j=next;
  }
}

static void logo(uint16_t* row,int y,uint16_t accent,uint16_t secondary) {
  if(y<67 || y>163)return;
  word(row,y,false,0,black); word(row,y,true,0,black);
  word(row,y,false,1,blend(secondary,black,2));
  word(row,y,true,1,blend(accent,black,4));
  word(row,y,false,2,pearl);
  word(row,y,true,2,accent);
}
} // anonymous

void visor(lgfx::LovyanGFX& g,int x,int y,uint32_t ms,bool moving) {
  g.fillRect(x,y,lensW,lensH,rgb(0x0c1021));
  const uint32_t phase=ms%2400;
  if(moving && phase>=2120 && phase<2200){
    g.fillRect(x+3,y+5,12,1,glass);g.fillRect(x+26,y+5,12,1,glass);
    return;
  }
  g.fillRect(x+1,y+3,39,3,glass);
  if(!moving)return;
  // Hard-edged reflection, clipped to the lens at both ends of the sweep.
  int q=(int)((ms%1200)/20)-8;
  for(int r=0;r<3;r++){
    const int a=q-r, b=a+5;
    int lo=a<1?1:a, hi=b>40?40:b;
    if(hi>lo)g.drawFastHLine(x+lo,y+3+r,hi-lo,pearl);
  }
}

void paint(lgfx::LovyanGFX& g,const Theme& t) {
  using namespace warrenart;
  static_assert(SW*2==320 && SH*2>=artH && RH+heroY<=artH && heroX+RW<=320,"startup art bounds");
  const int id=warrencompanion::tile(t.scene);
  const uint16_t *hero=colors+stride*id;
  const uint8_t *back=scenes[id],*front=warrenart::rabbit;
  glass=hero[14];
  // A 160-pixel decoded row and its 320-pixel composite. No second framebuffer.
  static uint16_t half[SW], row[2*SW];
  for(int y=0;y<artH;y++){
    if(!(y&1)){
      for(int x=0;x<SW;){
        uint8_t i;
        int n=run(back,i);
        const uint16_t ink=swap16(scenery[32*id+i]);
        while(n--)half[x++]=ink;
      }
    }
    for(int x=0;x<SW;x++){row[x*2]=half[x];row[x*2+1]=half[x];}
    if(y==heroY+RH || y==heroY+RH-1)span(row,heroX+3,81,black);
    if(y>=heroY && y<heroY+RH) {
      for(int x=0;x<RW;){
        uint8_t i;
        const int n=run(front,i);
        if(i)span(row,heroX+x,n,hero[i]);
        x+=n;
      }
    }
    logo(row,y,glass,t.greenDim);
    // The panel push uses the same byte order as the lock-screen renderer.
    // Reserve 0xffff for the transparency key, even with future palettes.
    for(int x=0;x<320;x++)if(row[x]==0xffff)row[x]=swap16(pearl);
    g.pushImage(0,y,320,1,(const lgfx::swap565_t*)row,lgfx::swap565_t(0xffff));
  }
  visor(g,lensX,lensY,0,false);
}

// A generic birthday greeting only after the final successful step. All
// decorations are outside the live visor and above the diagnostic area.
static void birthday(lgfx::LovyanGFX& g) {
  constexpr uint16_t gold=rgb(0xffda55), pink=rgb(0xff58b3), mint=rgb(0x54ffdf);
  const uint16_t colors[]={gold,pink,mint,pearl};
  static const uint16_t confetti[][2]={
    {107,15},{127,24},{145,11},{169,21},{188,9},{218,20},{239,10},{283,17},
    {301,10},{310,27},{116,53},{139,59},{182,54},{207,61},{268,55},{305,59},
    {7,51},{16,78},{11,117},{19,161},{120,180},{160,169},{203,181},{260,174},{295,166},{305,147}};
  int i=0;
  for(const auto& pos:confetti) {
    const int x=pos[0],y=pos[1];
    const uint16_t c=colors[i%4];
    if(i%5==1) warrencompanion::star(g,x,y,3,c);
    else {
      g.fillRect(x,y,2,2,c);
      g.fillRect(x+(i%2?1:-1),y+2,2,2,c);
    }
    ++i;
  }
  warrencompanion::type(g,123,32,"HAPPY",gold,2,2);
  warrencompanion::type(g,195,32,"BIRTHDAY!",pearl,2,2);
}

// The area below the stock bar is handed back to messages on the first error.
void statusLine(lgfx::LovyanGFX& g,const Theme& t,const char* version,bool ready) {
  if(ready && holidaycore::birthdayToday()) birthday(g);
  g.fillRect(0,206,320,34,t.bg);
  const char* state=ready?"READY":"LOADING";
  int x=40;
  for(const char* p=state;*p;p++,x+=7){
    const char s[2]={*p,0};
    warrencompanion::type(g,x,216,s,t.green);
  }
  if(!ready)for(int n=0;n<3;n++)g.fillRect(x+4*n,221,2,2,t.green);
#if defined(INW_M9) && INW_M9
  const char* device="M9";
#else
  const char* device="T-DECK";
#endif
  char text[27];snprintf(text,sizeof(text),"%s  V%.16s",device,version);
  x=281-(int)strlen(text)*6;
  for(const char* p=text;*p;p++,x+=6){
    const char s[2]={*p,0};
    if(*p=='.')g.fillRect(x+1,221,2,2,t.txt);
    else warrencompanion::type(g,x,216,s,t.txt);
  }
}

void goodbye(lgfx::LovyanGFX& g,const Theme& t,uint32_t ms,int32_t brk) {
  g.fillRect(0,0,320,240,t.bg);
  paint(g,t);
  if(brk<0)visor(g,lensX,lensY,ms,true);
  else if(brk>300){
    g.fillRect(lensX,lensY,lensW,lensH,rgb(0x0c1021));
    g.fillRect(lensX+4,lensY+5,12,1,glass);
    g.fillRect(lensX+25,lensY+5,12,1,glass);
  }
  const int n=brk<0?238:brk>=800?0:(800-brk)*238/800;
  g.drawRect(40,198,240,5,t.line);
  if(n)g.fillRect(41,199,n,3,t.green);
  warrencompanion::type(g,40,216,brk<0?"SAVING":"GOING DARK",t.green);
  warrencompanion::type(g,221,216,"RABBITMESH",t.txt);
}
} // namespace rmstart
#endif
