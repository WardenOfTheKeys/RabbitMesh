// A front-facing Warren view for the 320 x 240 T-Deck and M9. Leaves rows 0..17
// to the real system bar. No display driver, timers, persistence or radio calls.
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "theme.h"
#include "warren_art.h"
#include "warren_player.h"

namespace warrencompanion {

struct State {
  uint32_t level, into, next, tick; // monotonic animation tick, 100 ms
  uint8_t mood;
  const char *clock, *date;         // from the device's local formatters
  Show show;
};
enum { kTop=18, kFooter=214, kBase=207, kBackWidth=34 };
enum Action { kNone, kBack, kStats, kBadges, kQuests, kPet };
inline Action hit(int x,int y) {
  if (x<0 || x>=320 || y<kTop || y>=240) return kNone;
  if (y>=kFooter) return x<kBackWidth ? kBack : x<126 ? kStats : x<224 ? kBadges : kQuests;
  return x>=104 && x<216 && y>=22 ? kPet : kNone;
}
inline int tile(uint8_t s) {
  switch(s) {
    case SCENE_REDTEAM:return 1;     case SCENE_BLUETEAM:return 2;
    case SCENE_RHALLOWEEN:return 3;  case SCENE_RTHANKS:return 4;
    case SCENE_RXMAS:return 5;       case SCENE_RNEWYEAR:return 6;
    case SCENE_REASTER:return 7;     case SCENE_RJULY4:return 8;
    default:return 0;
  }
}
constexpr uint16_t rgb(uint32_t h) {
  return (uint16_t)(((h>>8)&0xf800)|((h>>5)&0x07e0)|((h&255)>>3));
}
constexpr uint16_t ink=rgb(0x090715), ice=rgb(0xfff9ff);
inline uint16_t swap16(uint16_t c) { return (uint16_t)((c<<8)|(c>>8)); }
inline int run(const uint8_t*& p,uint8_t& index) {
  const uint8_t v=*p++;
  index=v&31;
  return v>=224 ? 8+*p++ : 1+(v>>5);
}

// 160 x 100 scenery sampled at 2x. Exactly one scanline of scratch storage,
// copied synchronously to the navigation canvas twice. 0xffff is reserved.
template<class G> inline void scene(G& g,int id) {
  using namespace warrenart;
  const uint8_t* p=scenes[id];
  uint16_t pal[32];
  for(int i=0;i<32;i++) pal[i]=swap16(scenery[32*id+i]);
  static uint16_t row[SW*2];
  for(int y=kTop; y<kFooter; y+=2) {
    for(int x=0; x<SW*2;) {
      uint8_t ci;
      int len=run(p,ci);
      const uint16_t c=pal[ci];
      while(len--) { row[x++]=c; row[x++]=c; }
    }
    const lgfx::swap565_t* data=(const lgfx::swap565_t*)row;
    g.pushImage(0,y,SW*2,1,data,lgfx::swap565_t(0xffff));
    g.pushImage(0,y+1,SW*2,1,data,lgfx::swap565_t(0xffff));
  }
}

// Original 5 x 7 lettering. Draw solid pixel edges even on SmoothCanvas.
inline const uint8_t* glyph(char ch) {
  static const uint8_t f[][7]={
    {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},
    {30,1,1,14,1,1,30},{2,6,10,18,31,2,2},{31,16,16,30,1,1,30},
    {6,8,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},
    {14,17,17,15,1,2,12},
    {14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{15,16,16,16,16,16,15},
    {30,17,17,17,17,17,30},{31,16,16,30,16,16,31},{31,16,16,30,16,16,16},
    {15,16,16,23,17,17,15},{17,17,17,31,17,17,17},{14,4,4,4,4,4,14},
    {7,2,2,2,2,18,12},{17,18,20,24,20,18,17},{16,16,16,16,16,16,31},
    {17,27,21,21,17,17,17},{17,25,25,21,19,19,17},{14,17,17,17,17,17,14},
    {30,17,17,30,16,16,16},{14,17,17,17,21,18,13},{30,17,17,30,20,18,17},
    {15,16,16,14,1,1,30},{31,4,4,4,4,4,4},{17,17,17,17,17,17,14},
    {17,17,17,17,17,10,4},{17,17,17,21,21,21,10},{17,17,10,4,10,17,17},
    {17,17,10,4,4,4,4},{31,1,2,4,8,16,31},
    {0,4,4,0,4,4,0},{0,0,0,14,0,0,0},{0,0,0,0,0,4,8},
    {14,17,1,2,4,0,4},{0,0,0,0,0,0,0},{4,4,4,4,4,0,4},{4,4,8,0,0,0,0}
  };
  if(ch>='a'&&ch<='z') ch-=32;
  if(ch>='0'&&ch<='9') return f[ch-'0'];
  if(ch>='A'&&ch<='Z') return f[10+ch-'A'];
  if(ch=='!') return f[41];
  if(ch=='\'') return f[42];
  return f[ch==':'?36:ch=='-'?37:ch==','?38:ch=='?'?39:40];
}
template<class G> inline int type(G& g,int x,int y,const char* s,uint16_t c,int scale=1,int edge=0) {
  for(;*s;s++) {
    const uint8_t* a=glyph(*s);
    if(*s==':') x-=scale;
    for(int pass=(edge?0:1);pass<2;pass++) {
      const int d=pass?0:edge;
      for(int j=0;j<7;j++) {
        for(int k=0;k<5;) {
          if(!(a[j]&(16>>k))) {++k;continue;}
          int start=k++;
          while(k<5 && (a[j]&(16>>k))) ++k;
          g.fillRect(x+start*scale-d,y+j*scale-d,(k-start)*scale+2*d,scale+2*d,pass?c:ink);
        }
      }
    }
    x+=(*s==':'?5:6)*scale;
  }
  return x;
}
template<class G> inline void star(G& g,int x,int y,int r,uint16_t c) {
  g.drawFastHLine(x-r,y,2*r+1,c);
  g.drawFastVLine(x,y-r,2*r+1,c);
  if(r>=3)g.fillRect(x-1,y-1,3,3,c);
}
template<class G> inline void heart(G& g,int x,int y,int s,uint16_t c) {
  static const uint8_t bits[]={54,127,127,62,28,8};
  for(int pass=0;pass<2;pass++)for(int j=0;j<6;j++)for(int i=0;i<7;i++)
    if(bits[j]&(64>>i)) {
      int d=pass?0:1;
      g.fillRect(x+(i-3)*s-d,y+(j-3)*s-d,s+2*d,s+2*d,pass?c:ink);
    }
}
template<class G> inline void ambience(G& g,int id,uint32_t t,bool hideGhost=false) {
  // Only draw scenery, under the mascot, text and show props. One tick is 100 ms.
  if(id==1) {
    // Stagger the lamps on the two banks of server cabinets.
    for(int side=0;side<2;side++)for(int row=0;row<7;row++) {
      int x=side?274:32, y=87+14*row;
      int step=(t+7*side+14-row*2)%14;
      if(step>4) continue;
      uint16_t c=step<2?rgb(0xffeed0):rgb(0xff6247);
      g.drawFastHLine(x,y,10-step,c);
      g.fillRect(x+12,y-1,2,2,c);
    }
  } else if(id==2) {
    // The console display traces travel in opposite directions.
    for(int i=0;i<2;i++) {
      int x=i?266:29, y=i?121:118;
      int k=(t+(i?9:0))%22;
      for(int d=0;d<5;d++) {
        int a=(k+22-d)%22;
        g.drawFastVLine(x+(i?21-a:a),y+2+(a/3%3),7,d?rgb(0x35c6ff):rgb(0xdcffff));
      }
    }
    const int n=(t*2)%40;
    for(int a=0;a<7;a++)g.drawFastVLine(223+n-a,70+a,8,rgb(a?0x167fe4:0x71eaff));
  } else if(id==6 || id==8) {
    // Two independent expanding bursts with fading tips and reflected flecks.
    static const int8_t u[]={10,7,0,-7,-10,-7,0,7},v[]={0,7,10,7,0,-7,-10,-7};
    for(int side=0;side<2;side++){
      int k=(t+10*side)%20, x=side?(id==6?265:255):(id==6?67:125);
      int y=side?(id==6?60:52):52;
      uint16_t c=side?rgb(0xffb3d7):id==6?rgb(0xffd67b):rgb(0xa5dcff);
      if(k<16)for(int j=0;j<8;j++){
        int r=k*3/2+3;
        g.fillRect(x+u[j]*r/10,y+v[j]*r/10+k*k/45,2,2,k<4?ice:c);
        if(k<11)g.fillRect(x+u[j]*(r-2)/10,y+v[j]*(r-2)/10,1,1,c);
      }
      if(k<4)star(g,x,y,3-k,c);
      for(int i=0;i<3;i++)g.drawFastHLine((side?235:76)+(t+13*i)%17,151+i*7,3+(k+i)%6,c);
    }
  } else if(id==3) {
    static const int8_t drift[]={0,1,2,3,3,2,1,0,-1,-2,-3,-3,-2,-1};
    int bx=221+int((t*2)%88), by=73+drift[t%14];
    int flap=(t/2%2)?1:-1;
    for(int j=-1;j<=1;j+=2){
      g.fillRect(bx+j*3,by+flap,3,2,ink);
      g.fillRect(bx+j*5,by+flap*3,3,2,ink);
    }
    g.fillRect(bx,by,3,3,ink);
    if(hideGhost)return; // The Halloween show supplies its own ghost.

    const int x=242+drift[(t/4)%14], y=132+drift[(t/2)%14];
    g.fillRect(x-6,y-4,13,13,ink); g.fillRect(x-4,y-6,9,5,ink);
    g.fillRect(x-5,y-3,11,9,ice); g.fillRect(x-3,y-5,7,4,ice);
    for(int k=-5;k<5;k+=4)g.fillRect(x+k,y+6,3,2,ice);
    g.fillRect(x-3,y-1,2,3,ink); g.fillRect(x+1,y-1,2,3,ink);
  } else {
    const bool rain=id==0, snow=id==5;
    const int n=rain?26:snow?36:13;
    for(int i=0;i<n;i++) {
      int y=kTop+2+(int)((i*61u+t*(rain?7u:(i%2+1u)))%183u);
      int x=2+(int)((i*113u+(rain?0u:t*(i%2+1u)))%313u);
      if(rain) {
        g.drawFastVLine(x,y,3,rgb(0x998bd4));
        g.drawFastVLine(x-1,y+3,2,rgb(0x504d90));
      } else if(snow) {
        if(!(i%6))star(g,x,y,1,ice); else g.fillRect(x,y,1+i%2,1+i%2,ice);
      } else {
        const uint16_t col=id==4?rgb(i%2?0xffb225:0xdc491f):rgb(i%2?0xf58fc1:0xffecfa);
        if(id==4) {
          g.fillRect(x,y,3,2,col);
          g.drawFastHLine(x+2,y+((t/4+i)%2?2:-1),2,col);
          g.fillRect(x-1,y+2,1,1,rgb(0x814024));
        } else {
          g.fillRect(x,y,2,2,col);
          g.fillRect(x+2,y+((t/3+i)%2?1:-1),2,1,ice);
        }
      }
    }
  }
}


} // namespace warrencompanion
#include "warren_celebrations.h"
namespace warrencompanion {

// The visor, white muzzle, ear and aerial move together. Breathing only
// changes the length of the jacket at its hem. Neither boot moves at rest.
template<class G> inline void character(G& g,int id,const State& s,int lift=0,bool blinkNow=false,int centerX=160) {
  using namespace warrenart;
  static const int8_t jump[]={0,0,2,5,7,6,4,1,0,0,0,0,0,0,0};
  const uint32_t t=s.tick;
  const uint8_t m=s.mood&3, tap=s.show.kind?party::bounce(id,s.show):0;
  const int x0=centerX-RW/2, y0=kBase+1-RH-jump[tap]-lift;
  const int breath=(t/(m==0?18u:m==3?6u:11u))%2;
  const int shift=tap?(tap==1 || tap==8 ? 2 : 0):breath;
  const int sy=y0+shift;
  const uint16_t* pal=colors+stride*id;
  const uint8_t* p=rabbit;
  // A footprint on the ground, independent of the jump.
  const int w=tap?39-jump[tap]:39;
  g.fillRect(centerX-w,kBase-1,2*w,4,rgb(0x19112e));
  g.fillRect(centerX+4-w,kBase+3,2*w-8,1,rgb(0x251637));
  for(int y=0;y<RH;y++) {
    for(int x=0;x<RW;) {
      uint8_t i;
      const int n=run(p,i);
      if(i && (y>=124+shift || y<124)) {
        const int yy=y0+y+(y<124?shift:0);
        g.drawFastHLine(x0+x,yy,n,pal[i]);
      }
      x+=n;
    }
  }
  const int vx=x0+42, vy=sy+62;
  uint16_t lens=pal[14];
  const bool blink=blinkNow || (t%47==0 || (m==0 && t%47<4));
  g.fillRect(vx-20,vy-4,41,9,rgb(0x0c1021));
  if(s.show.kind!=kIdle) {
    party::face(g,id,s.show,vx,vy,lens);
  } else if(blink || m==0) {
    for(int d=-1;d<=1;d+=2) {
      g.fillRect(vx+11*d-6,vy+1,12,blink?1:2,lens);
      if(!blink)g.fillRect(vx+11*d-4,vy+3,8,1,lens);
    }
    if(m==0) {
      const int b=(t/4)%4;
      type(g,214,90-b,"Z",ice,1,1);
      type(g,224,74-b,"Z",ice,2,1);
    }
  } else if(m==3) {
    for(int d=-1;d<=1;d+=2) {
      for(int j=0;j<5;j++) {
        g.fillRect(vx+11*d-j-1,vy-3+j,3,3,lens);
        g.fillRect(vx+11*d+j-1,vy-3+j,3,3,lens);
      }
      g.fillRect(vx+15*d-2,vy+9,5,2,rgb(0xf694b2));
    }
    star(g,105,81,1+(t/3)%4,rgb(0xffdf72));
    star(g,213,68,4-(t/3)%4,ice);
    star(g,220,80,2,rgb(0xffdf72));
  } else if(m==2) {
    const int offset=t%40<14?3:t%40<29?-3:0;
    g.fillRect(vx-14+offset,vy-2,5,6,lens);
    g.fillRect(vx+7+offset,vy-3,6,7,lens);
    g.fillRect(vx+6+offset,vy-2,8,5,lens);
    type(g,215,71-(int)(t/7%2),"?",rgb(0xffdd5e),3,1);
  } else {
    g.fillRect(vx-19,vy-1,39,3,lens);
    const int q=(t*2)%62;
    if(q<36) g.fillRect(vx-19+q,vy-1,4,3,ice);
  }
  // Radio heartbeat. The icon has no relationship to real transmission.
  g.fillRect(x0+63,sy+87,8,3,tap?ice:rgb(0xffba38));
  if(t%10<4 || tap)g.fillRect(x0+69,sy+72,2,2,tap?ice:lens);
}

template<class G> inline void hud(G& g,const Theme& theme,const State& s) {
  char hm[6]={};
  int i=0;
  while(i<5 && s.clock[i] && (s.clock[i]==':' || s.clock[i]=='-' ||
        (s.clock[i]>='0' && s.clock[i]<='9'))) { hm[i]=s.clock[i]; ++i; }
  const int end=type(g,11,31,hm,ice,3,2);
  if(s.clock[i]) type(g,end+1,45,s.clock+i,ice,1,1);
  if(s.date[0]) type(g,11,59,s.date,ice,1,1);
  // XP always uses the app's current level cost. Keep it safe at zero.
  static const char* const moodName[]={"SLEEPY","CALM","CURIOUS","EXCITED"};
  char lv[20];
  snprintf(lv,sizeof lv,"LV %lu",(unsigned long)s.level);
  const uint16_t dark=rgb(0x100e22);
  g.fillRect(8,183,100,22,dark); g.fillRect(10,181,96,26,dark);
  g.fillRect(8,185,2,17,theme.green);
  type(g,15,187,lv,theme.green);
  const char* name=moodName[s.mood&3];
  type(g,103-(int)strlen(name)*6,187,name,ice);
  const int pct=s.next ? (int)((uint64_t)88*(s.into>s.next?s.next:s.into)/s.next) : 0;
  g.fillRect(15,198,88,3,rgb(0x44395f));
  if(pct)g.fillRect(15,198,pct,3,theme.green);
}
template<class G> inline void navigation(G& g,const Theme& theme) {
  g.fillRect(0,kFooter,320,240-kFooter,theme.panel);
  g.drawFastHLine(0,kFooter,320,theme.green);
#if defined(INW_M9) && INW_M9
  auto keyHint=[&](int x,const char* key,const char* action) {
    const int w=6*(int)strlen(key)+7;
    g.fillRect(x,220,w,15,theme.green);
    type(g,x+4,224,key,ink);
    type(g,x+w+5,224,action,ice);
  };
  keyHint(5,"CENTER","STATS");
  keyHint(128,"UP","PLAY");
  g.fillRect(229,220,32,15,theme.green);
  for(int j=0;j<=4;j++){
    g.fillRect(235+j,227-j,2,2,ink);g.fillRect(235+j,227+j,2,2,ink);
    g.fillRect(253-j,227-j,2,2,ink);g.fillRect(253-j,227+j,2,2,ink);
  }
  type(g,267,224,"TABS",ice);
#else
  for(int i=0;i<6;i++) {
    g.fillRect(11+i,226-i,3,2,theme.green);g.fillRect(11+i,227+i,3,2,theme.green);
  }
  const int edge[]={kBackWidth,126,224};
  const char* const names[]={"STATS","BADGES","QUESTS"};
  for(int i=0;i<3;i++) {
    g.drawFastVLine(edge[i],kFooter+5,16,theme.line);
    int x=edge[i]+(i==0?11:6);
    if(!i) {
      for(int j=0;j<3;j++)g.fillRect(x+4*j,229-j*4,3,5+j*4,theme.green);
    } else if(i==1) {
      g.fillRect(x+1,228,4,6,theme.green);g.fillRect(x+7,228,4,6,theme.green);
      g.fillRect(x+2,220,8,10,theme.green);g.fillRect(x,222,12,6,theme.green);
      g.fillRect(x+4,223,4,4,theme.panel);
    } else {
      for(int j=0;j<3;j++) {
        g.fillRect(x,221+j*5,2,2,theme.green);
        g.fillRect(x+4,221+j*5,8,2,theme.green);
      }
    }
    type(g,x+16,220,names[i],theme.txt,2);
  }
#endif
}
template<class G> inline void draw(G& g,const Theme& theme,const State& s,bool footer=true) {
  const int id=tile(theme.scene);
  scene(g,id);
  ambience(g,id,s.tick,id==3 && s.show.kind!=kIdle);
  if(s.show.kind) party::backdrop(g,id,s.show);
  character(g,id,s);
  if(s.show.kind) party::play(g,id,s.show);
  hud(g,theme,s);
  if(footer)navigation(g,theme);
}
} // namespace warrencompanion
