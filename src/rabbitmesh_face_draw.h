// Included only in the companion's translation unit, along with the shared art.
#pragma once
#include "rabbitmesh_face.h"
#if RM_HANDHELD
#include "warren_companion.h"
namespace rmface {
namespace wc=warrencompanion;
using wc::rgb;
using wc::run;
using wc::type;
using wc::ice;
using wc::ink;
static uint16_t blend565(uint16_t a,uint16_t b,int k){
  const int r=16-k;
  return (uint16_t)((((a&0xf81f)*r+(b&0xf81f)*k)>>4&0xf81f)|
                    (((a&0x7e0)*r+(b&0x7e0)*k)>>4&0x7e0));
}
// Chat walls use low-luminance versions of the lock scenes. Decode one row
// at a time, with no panel-sized image, sprite copy or additional timer.
void wallpaper(lgfx::LovyanGFX& g,const Theme&t,int y,int h){
  using namespace warrenart;
  if(h<1)return;
  const int id=wc::tile(t.scene);
  const uint8_t* data=scenes[id];
  const uint16_t night=blend565(t.bg,rgb(0x09091d),7);
  uint16_t colors[7][32];
  for(int k=0;k<=6;k++)for(int n=0;n<32;n++){
    colors[k][n]=wc::swap16(blend565(night,scenery[id*32+n],k));
  }
  static uint16_t line[SW*2];
  for(int row=0;row<SH;row++){
    for(int x=0;x<SW;){
      uint8_t ci;int len=run(data,ci);
      while(len--){
        int side=x<SW/2?x:SW-x-1;
        int amt=side<45?6-side/10:2;
        if((id==4 || id==7) && amt>=3)amt-=2;
        if(row<13)amt=amt*row/13;
        if(row>83)amt=amt*(SH-row)/17;
        line[x*2]=line[x*2+1]=colors[amt][ci];++x;
      }
    }
    for(int j=row*h/SH;j<(row+1)*h/SH;j++)
      g.pushImage(0,y+j,SW*2,1,(const lgfx::swap565_t*)line,lgfx::swap565_t(0xffff));
  }
}
// The city behind each compact header is from the matching lock scene.
void skyline(lgfx::LovyanGFX& g,const Theme& t,int top,int h,int l,int r,uint16_t night){
  using namespace warrenart;
  const int id=wc::tile(t.scene);
  const uint8_t *src=scenes[id];
  static uint16_t scan[SW*2];
  for(int y=0;y<h && y<SH;y++){
    for(int x=0;x<SW;){
      uint8_t i;int len=run(src,i);
      const uint16_t c=scenery[32*id+i];
      while(len--){
        int k=x*2<l ? l-x*2:x*2>r?x*2-r:0;
        const uint16_t v=wc::swap16(k>=32?c:k?blend565(night,c,k/2):night);
        scan[2*x]=v;scan[2*x+1]=v;++x;
      }
    }
    g.pushImage(0,top+y,SW*2,1,(const lgfx::swap565_t*)scan,lgfx::swap565_t(0xffff));
  }
}
// Sample the same native pixels as the full figure. Clip off the coat at the frame edge.
void portrait(lgfx::LovyanGFX& g,const Theme& t,int x0,int y0,int w,int h,uint32_t ms){
  using namespace warrenart;
  if(w<8 || h<=0)return;
  const uint16_t* pal=colors+stride*wc::tile(t.scene);
  const uint8_t* data=warrenart::rabbit;
  for(int y=0;y<RH && (y*w+RW/2)/RW<h;y++){
    const int yy=(y*w+RW/2)/RW,b=((y+1)*w+RW/2)/RW;
    for(int x=0;x<RW;){
      uint8_t ci;int len=run(data,ci);
      int a=(x*w+RW/2)/RW;x+=len;
      int z=(x*w+RW/2)/RW;
      if(ci && b>yy && z>a)g.fillRect(x0+a,y0+yy,z-a,(b<h?b:h)-yy,pal[ci]);
    }
  }
  const int xx=x0+(22*w+44)/88, yy=y0+(62*w+44)/88, vw=(41*w+44)/88;
  if(yy>=y0+2 && yy+2<y0+h){
    g.fillRect(xx,yy-2,vw,5,rgb(0x0c1021));
    if(ms%4900<90 && ms>0){
      g.drawFastHLine(xx+1,yy+1,vw/3,pal[14]);
      g.drawFastHLine(xx+vw-vw/3-1,yy+1,vw/3,pal[14]);
    } else {
      g.fillRect(xx+1,yy-1,vw-2,2,pal[14]);
      int q=(ms/70)%(vw+7);if(q>0 && q+3<vw)g.fillRect(xx+q,yy-1,3,2,ice);
    }
  }
}

static void plaque(lgfx::LovyanGFX& g,int x,int y,int w,int h,uint16_t c){
  g.fillRect(x+3,y,w-6,h,c);g.fillRect(x+1,y+1,w-2,h-2,c);g.fillRect(x,y+3,w,h-6,c);
}
static void speech(lgfx::LovyanGFX& g,const Theme& t,const Lock& s){
  // Lay out the complete line once per frame, then reveal the typed prefix.
  // Words never jump between lines. The tail ends beside the radio, outside the face.
  const char* str=s.line;
  const int n=(int)strlen(str);
  int a[6]={},b[6]={},rows=0,maxLen=0;
  for(int pos=0;pos<n && rows<6;){
    while(pos<n && str[pos]==' ')pos++;
    if(pos==n)break;
    int end=n-pos>15?pos+15:n;
    if(end<n && str[end]!=' '){
      int cut=end;
      while(cut>pos && str[cut]!=' ')--cut;
      if(cut>pos)end=cut;
    }
    a[rows]=pos;b[rows]=end;
    if(end-pos>maxLen)maxLen=end-pos;
    pos=end;++rows;
  }
  if(!rows)return;
  const int h=rows*12+11,w=maxLen*6+14,x=211,y=98-h/2;
  plaque(g,x,y,w,h,t.green);
  plaque(g,x+1,y+1,w-2,h-2,ink);
  for(int i=0;i<7;i++)g.drawFastVLine(x-6+i,99-i/2,1+i,t.green);
  for(int j=0;j<rows;j++){
    for(int k=a[j];k<b[j] && k<s.typed;k++){
      const int xx=x+7+(k-a[j])*6,yy=y+7+j*12;
      char ch=str[k];
      if(ch=='.')g.fillRect(xx+2,yy+5,2,2,ice);
      else if(ch==',' || ch=='!' || ch=='?' || ch==':' || ch=='-' || ch=='\'' ||
             (ch>='a' && ch<='z')||(ch>='A' && ch<='Z')||(ch>='0' && ch<='9')){
        char buf[2]={ch,0};type(g,xx,yy,buf,ice);
      }else if(ch!=' '){g.drawFastHLine(xx+1,yy+3,3,t.green);}
    }
  }
}
static void clockFace(lgfx::LovyanGFX& g,const Theme& t,const Lock&s){
  int y=s.signalLeft?66:34;
  char nums[6]={};int i=0;
  while(i<5 && s.clock[i] && (s.clock[i]==':'||s.clock[i]=='-'||(s.clock[i]>='0' && s.clock[i]<='9'))){
    nums[i]=s.clock[i];i++;
  }
  int x=type(g,9,y,nums,ice,3,2);
  if(s.clock[i] && strlen(s.clock+i)<=3)type(g,x,y+14,s.clock+i,ice,1,1);
  if(s.date && *s.date){
    char d[17]={};snprintf(d,sizeof d,"%.16s",s.date);
    type(g,10,y+30,d,ice,1,1);
  }
  int tagY=y+49;
  auto tag=[&](const char* s2,uint16_t color){
    const int width=(int)strlen(s2)*6+15;
    plaque(g,8,tagY,width,19,ink);
    g.fillRect(9,tagY+4,2,11,color);
    type(g,17,tagY+6,s2,color);tagY+=23;
  };
  if(s.unread){
    char un[18];snprintf(un,sizeof un,"%u UNREAD",(unsigned)s.unread);
    tag(un,t.amber);
  }
  if(!s.radio)tag("NO RADIO",rgb(0xff758b));
  if(s.birthday)tag("HAPPY BIRTHDAY",rgb(0xffdc67));
}
void lock(lgfx::LovyanGFX& g,const Theme& t,const Lock&s){
  const int id=wc::tile(t.scene);
  uint32_t tick=s.ms/100;
  wc::scene(g,id);
  wc::ambience(g,id,tick);
  const uint8_t mood=s.tired?0:s.dizzy||s.smile?3:1;
  const wc::State pose={0,0,0,tick,mood,s.clock,s.date,{wc::kIdle,0}};
  // The ear has eight pixels of headroom. Never repaint the system bar.
  const int lift=s.hop>7?7:s.hop<0?0:s.hop;
  wc::character(g,id,pose,lift,s.blink);
  clockFace(g,t,s);
  if(s.line && *s.line && s.typed>0){
    const int dy=26-lift+int((tick/(mood==0?18u:mood==3?6u:11u))%2);
    if(s.mouth)g.fillRect(158,dy+75,5,2,rgb(0x52234c));
    g.fillRect(179,dy+87,8,3,s.mouth?ice:t.amber);
    speech(g,t,s);
  }
  g.fillRect(0,214,320,26,t.panel);
  g.drawFastHLine(0,214,320,t.green);
  if(s.toast)return;
  // Keep the existing rotating quips. The control hint owns the first eleven seconds.
  const bool quote=s.quip && s.quip[0] && strlen(s.quip)<=49;
  if(quote){
    type(g,(320-(int)strlen(s.quip)*6)/2,224,s.quip,t.txt);
    return;
  }
#if defined(INW_M9) && INW_M9
  const char* hint=s.restricted?"CENTER OR ROUND KEY TO UNLOCK":"ANY KEY TO UNLOCK";
#else
  const char* hint=s.restricted?"SWIPE UP OR CLICK":"SWIPE UP OR PRESS A KEY";
#endif
  int x=(320-((int)strlen(hint)*6+18))/2;
  g.drawRect(x,225,10,8,t.green);
  g.drawRect(x+2,220,6,6,t.green);g.fillRect(x+4,227,2,3,t.green);
  type(g,x+18,224,hint,ice);
}
} // namespace rmface
#endif
