// Included from warren_companion.h after the pixel text and sprite helpers.
// Distances are in T-Deck pixels, time in 100 ms ticks. The user can interrupt
// any performance. No random global state or additional frame buffer required.
#pragma once
#include "warren_props.h"

namespace warrencompanion { namespace party {
using namespace warrenprops;
constexpr uint16_t pink=rgb(0xff459c),gold=rgb(0xffd74b),aqua=rgb(0x34fff0),
  red=rgb(0xff2848),blue=rgb(0x429aff),plum=rgb(0x241333),violet=rgb(0xbe82ff);
inline int clip(int v,int lo,int hi){return v<lo?lo:v>hi?hi:v;}
inline int wave(int t) {
  static const int8_t w[]={0,2,3,4,4,4,3,2,0,-2,-3,-4,-4,-4,-3,-2};
  return w[t&15];
}
// Parabolic path with a fixed landing point.
inline int arc(int t,int duration,int height) {
  return t<0||t>duration ? 0 : (4*height*t*(duration-t)+duration*duration/2)/(duration*duration);
}
inline int rise(int t,int duration,int distance) {
  int left=duration-clip(t,0,duration);
  return distance-distance*left*left/(duration*duration);
}
template<class G> inline void span(G& g,int x,int y,int w,uint16_t c) {
  if(y<kTop||y>=kFooter||x>=320||x+w<=0)return;
  if(x<0){w+=x;x=0;}
  if(w>320-x)w=320-x;
  if(w>0)g.drawFastHLine(x,y,w,c);
}
// x anchors the centre, base is the last row. The gift opens at a straight
// seam. The eggshell splits on the same sawtooth path in both halves.
enum Piece { whole, lid, box, shellTop, shellBase, bird };
template<class G> inline void sprite(G& g,const Sprite& a,int x,int base,Piece part=whole,
                                    int stride=0,bool reverse=false,int limit=kFooter-1) {
  const uint8_t* p=a.pixels;
  for(int j=0;j<a.h;++j) {
    const int yy=base-a.h+1+j;
    if(yy>limit)break;
    for(int i=0;i<a.w;) {
      uint8_t idx;
      int len=run(p,idx);
      if(idx && !(part==lid&&j>=35) && !(part==box&&j<35)) {
        const int xx=x-a.w/2+(reverse?a.w-i-len:i);
        if((part==shellTop||part==shellBase)&&j>=24&&j<=32) {
          for(int k=0;k<len;k++) {
            int step=(i+k)%12;
            int cut=25+(step>6?12-step:step);
            if((j<cut)==(part==shellTop))span(g,xx+k,yy,1,j==cut||j+1==cut?ink:a.colors[idx]);
          }
        } else if(!((part==shellTop&&j>32)||(part==shellBase&&j<24))) {
          int dx=0,dy=0;
          if(part==bird && j>=54) {
            bool lift=stride!=0 && ((i<a.w/2)==(stride>0));
            dx=(j-53)*(lift?-3:2)/9; dy=lift?-2:0;
          }
          span(g,xx+dx,yy+dy,len,a.colors[idx]);
        }
      }
      i+=len;
    }
  }
}
// A pixel-cut speech bubble at right, clear of the rabbit and its radio.
template<class G> inline void message(G& g,int y,const char* a,const char* b,
                                    uint16_t accent) {
  const int h=b[0]?45:26;
  const int x=206,w=110;
  for(int d=0;d<3;d++) {
    const uint16_t c=d==0?ink:d==1?accent:plum;
    g.fillRect(x+5,y+d,w-10,h-2*d,c);
    g.fillRect(x+d,y+5,w-2*d,h-10,c);
    g.fillRect(x+2+d,y+2+d,w-4-2*d,h-4-2*d,c);
  }
  g.fillRect(x-3,y+h-12,7,5,ink);g.fillRect(x-6,y+h-8,9,4,ink);
  g.fillRect(x-2,y+h-10,6,2,accent);g.fillRect(x-4,y+h-8,5,2,accent);
  type(g,262-6*(int)strlen(a),y+6,a,accent,2);
  if(*b)type(g,262-6*(int)strlen(b),y+25,b,ice,2);
}
inline uint8_t bounce(int id,const Show& e) {
  const int t=e.frame;
  const int beat=e.kind==kBirthday?25:id==3?14:id==4?20:id==5?17:id==6?30:id==7?18:id==8?11:1;
  int n=t-beat;
  if(n>=0&&n<10)return (uint8_t)(n+1);
  if((id==4||id==6||id==7||e.kind==kBirthday)&&n>=15&&n<24)return (uint8_t)(n-14);
  return 0;
}
template<class G> inline void face(G& g,int id,const Show& e,int x,int y,uint16_t lens) {
  const int t=e.frame;
  if(e.kind==kBirthday&&t>=12&&t<26) {
    for(int sign=-1;sign<=1;sign+=2) {
      g.fillRect(x+sign*11-5,y+1,10,2,aqua);
      g.fillRect(x+sign*11-3,y+3,6,1,aqua);
    }
    g.fillRect(x-6,y+11,15,4,rgb(0xfff8ff));
    g.fillRect(x+1,y+11,5,4,plum);g.fillRect(x+2,y+13,3,2,pink);
    g.fillRect(x-17,y+10,5,2,rgb(0xf694b2));
    g.fillRect(x+14,y+10,5,2,rgb(0xf694b2));
  } else if((e.kind==kBirthday && t>=26)||(e.kind==kSceneShow&&id<3&&t<17)){
    heart(g,x-10,y,1,pink);heart(g,x+10,y,1,pink);
  } else if(id==6&&t<30&&e.kind!=kBirthday){
    char num[]={(char)('3'-t/10),0};
    type(g,x-2,y-3,num,gold);g.fillRect(x-17,y,9,1,lens);g.fillRect(x+9,y,9,1,lens);
  } else if(id==8&&t>10&&e.kind!=kBirthday){
    for(int k=0;k<6;k++)g.fillRect(x-18+6*k,y-2,6,5,(k+t/2)%3==0?blue:(k+t/2)%3==1?ice:red);
  } else if(id==3&&t>=12&&t<32&&e.kind!=kBirthday){
    for(int i=-1;i<=1;i+=2)for(int r=0;r<4;r++)g.fillRect(x+10*i-r,y-3+r*2,2*r+1,2,gold);
    g.fillRect(x-6,y+11,15,4,rgb(0xfff8ff));g.fillRect(x-2,y+10,5,5,plum);g.fillRect(x-1,y+13,3,2,pink);
  } else if(t<14 || t>49 || (id<3&&t>17&&e.kind!=kBirthday)) {
    for(int sign=-1;sign<=1;sign+=2)g.fillRect(x+10*sign+1,y-3,6,7,lens);
  } else {
    for(int side=-1;side<=1;side+=2) {
      for(int j=-4;j<=4;j++)g.fillRect(x+10*side+j,y-3+(j<0?-j:j),2,3,lens);
      g.fillRect(x+side*14-2,y+9,5,2,rgb(0xff8ca9));
    }
  }
}
// Traces expand outward and fall under gravity, keeping all light inside the scene.
template<class G> inline void burst(G& g,int x,int y,int age,int radius,uint16_t c,uint16_t alt) {
  if(age<0||age>18)return;
  static const int8_t unit[20]={0,10,19,26,30,32,30,26,19,10,0,-10,-19,-26,-30,-32,-30,-26,-19,-10};
  for(int i=0;i<20;i++) {
    const int len=i%2 ? radius*3/4 : radius;
    for(int j=0;j<(age<12?3:2);j++) {
      int f=age-j;
      if(f<0 || (f>12 && ((i+f)%4==0)))continue;
      int r=rise(f,18,len);
      int xx=x+unit[i]*r/32, yy=y+unit[(i+5)%20]*r/32+f*f/16;
      const uint16_t col=j ? (i%2?c:alt) : (f<7?ice:(i%2?alt:c));
      span(g,xx-1,yy,j?2:3,col);
      if(!j&&f<14){span(g,xx,yy-1,1,col);span(g,xx,yy+1,1,col);}
    }
  }
  if(age<5)star(g,x,y,6-age,ice);
}
template<class G> inline void confetti(G& g,int age) {
  if(age<0||age>48)return;
  static const uint16_t hues[]={aqua,pink,gold,ice,violet,red};
  for(int i=0;i<72;i++) {
    const int a=age-(i*7%11);
    if(a<0)continue;
    const int x=(i&1?264:56)+((i*37%23)-11)*a/3 + wave(i+a);
    const int y=175+i%13-(13+i*11%8)*a+(a*a)/2;
    const int w=(a+i)%5>1?4:2;
    for(int n=0;n<6-w;n++)span(g,x+(n>>1),y+n,w,hues[i%6]);
  }
}
template<class G> inline void balloon(G& g,int x,int y,uint16_t c,int t) {
  for(int k=0;k<38;k++)span(g,x+wave(t+k/3)/2,y+19+k,1,ice);
  static const uint8_t widths[]={4,8,10,12,13,14,14,14,14,13,12,11,10,8,6,4,2};
  for(int i=0;i<17;i++) {
    int r=widths[i];
    for(int j=0;j<2;j++) {
      int row=y-17+2*i+j;
      span(g,x-r-1,row,2*r+3,ink);
      if(i)span(g,x-r+1,row,2*r-1,c);
      if(i>2 && i<7)span(g,x-r+4,row,3,ice);
      if(i>=8&&i<15)span(g,x+r-3,row,2,plum);
    }
  }
  for(int n=0;n<4;n++)span(g,x-n,y+17+n,2*n+1,c);
}
template<class G> inline void backdrop(G& g,int id,const Show& e) {
  const int t=e.frame;
  if(e.kind==kBirthday) {
    confetti(g,t-25);
    const int up=rise(t,14,138)+rise(t-69,10,130);
    balloon(g,26+wave(t),248-up+wave(t/2),pink,t);
    balloon(g,75+wave(t+5),250-up+wave(t/2+4),aqua,t);
    balloon(g,51+wave(t/2),229-up+wave(t/2+9),gold,t);
  } else if(id==6||id==8) {
    const int f=t-(id==6?30:11);
    burst(g,259,83,f,55,id==6?gold:red,id==6?pink:ice);
    burst(g,59,105,f-6,47,id==6?pink:blue,id==6?violet:ice);
    burst(g,284,114,f-14,33,id==6?aqua:red,ice);
    if(id==8) {
      burst(g,56,132,f-24,55,red,blue);
      burst(g,251,71,f-30,51,blue,ice);
      burst(g,98,81,f-34,34,red,ice);
    } else confetti(g,f);
  } else if(id==3) {
    for(int i=0;i<3;i++) {
      const int x=334-t*7+i*35, y=69+i*13+wave(t+4*i);
      for(int d=-1;d<=1;d+=2)for(int k=0;k<10;k++) {
        const int yy=y+((t+i)%4<2?-k/2:k/2);
        span(g,x+d*k,yy,1,ink);span(g,x+d*k,yy+1,2,ink);
        if(k<7)span(g,x+d*k,yy+2,1,ink);
      }
      span(g,x,y+2,2,gold);
    }
  } else if(id==5) {
    for(int i=0;i<21;i++) {
      int x=10+15*i,y=22+((i%8)*(8-i%8))/2;
      g.fillRect(x,y,1,2,ink);
      const uint16_t col=(i+t/4)%4==0?ice:i%3==0?red:i%3==1?gold:aqua;
      g.fillRect(x-2,y+2,5,4,col);g.fillRect(x-1,y+6,3,1,col);
    }
  }
}

template<class G> inline void birthday(G& g,const Show& e) {
  const int t=e.frame;
  const int x=259, base=273-rise(t,10,67)+rise(t-71,9,80);
  if(t>=4&&t<74)message(g,33,"HAPPY","BIRTHDAY",gold);
  sprite(g,cake,x,base);
  for(int i=0;i<3;i++) {
    const int cx=x-16+i*16,y=base-49;
    for(int k=0;k<17;k++) {
      span(g,cx-3,y-k,7,ink);
      if(k<16)span(g,cx-2,y-k,5,(k/3)%2?ice:i==0?pink:i==1?aqua:violet);
    }
    span(g,cx,y-17,1,ink);span(g,cx,y-18,1,ink);
    const int a=t-19-i*3;
    if(a<0) {
      int h=10+wave(t*2+5*i)/2;
      for(int k=0;k<h;k++) {
        int r=k<3?2:k<6?3:1;
        int dx=k*(a>-5?5:wave(t*3+i)/2)/h;
        span(g,cx-r-1+dx,y-19-k,2*r+3,ink);
        span(g,cx-r+dx,y-19-k,2*r+1,k<4?gold:rgb(0xff7420));
        if(k<5)span(g,cx+dx,y-19-k,2,ice);
      }
    } else if(a<10) {
      for(int k=0;k<3;k++) {
        const int xx=cx+wave(a*2+k*2)+a;
        span(g,xx,y-20-a*2-3*k,2,ice);
      }
    }
  }
  for(int i=0;i<3;i++) {
    int a=t-12-i*3;
    if(a>=0&&a<10) {
      int x0=175+10*a, y0=102+2*a+wave(a+i);
      for(int k=0;k<10;k++)span(g,x0+k,y0+(k/5),2,ice);
      span(g,x0+6,y0-3,5,aqua);
    }
  }
  if(t>=26&&t<66) {
    heart(g,99+wave(t/3),100+wave(t/2),2,pink);
    star(g,217,115+wave(t/2),3,gold);star(g,302,128+wave(t/2+8),3,aqua);
  }
}
template<class G> inline void pulse(G& g,int id,int t) {
  const uint16_t color=id==1?red:id==2?blue:aqua;
  for(int i=0;i<3;i++) {
    int a=t-i*4;
    if(a<0||a>12)continue;
    int r=5+4*a;
    for(int k=-r;k<=r;k++)span(g,183+r-k*k/(2*r),99+k,2,color);
  }
  const int x=257,y=119-rise(t,10,24)+wave(t)+rise(t-23,6,5);
  if(t>4&&t<28) {
    if(!id) {
      g.fillRect(x-17,y-12,35,25,ink);g.fillRect(x-15,y-10,31,21,color);
      for(int i=-15;i<=15;i++)span(g,x+i,y+2-(i<0?-i:i)*3/4,2,plum);
      heart(g,x,y+3,1,pink);
    } else {
      for(int j=0;j<33;j++) {
        int w=j<17?15:15-(j-17)*15/16;
        span(g,x-w-1,y-16+j,2*w+3,ink);span(g,x-w,y-16+j,2*w+1,color);
        if(w>3&&j>=3)span(g,x-w+3,y-16+j,2*w-5,plum);
      }
      if(id==1)type(g,x-5,y-10,"!",ice,2);else {
        for(int k=-6;k<=7;k++)span(g,x+k,y+4-(k<-2?-2-k:k+2),2,ice);
      }
    }
    if(t<19)heart(g,222,80+wave(t),2,pink);
  }
}
template<class G> inline void play(G& g,int id,const Show& e) {
  if(e.kind==kBirthday) { birthday(g,e); return; }
  const int t=e.frame;
  if(id<3){ pulse(g,id,t);return; }
  const int out=rise(t-51,8,98);
  if(id==3) {
    const int base=207+70-rise(t,9,70)+out-arc(t-8,7,5);
    int x=258+wave(2*t)*(t>=7&&t<15);
    const int height=rise(t-11,12,68)-rise(t-42,10,68);
    if(t>=11&&t<52)sprite(g,ghost,256+wave(t/2),base-height+wave(t)/2,whole,0,false,base-20);  // hidden behind the pumpkin, never below it
    sprite(g,pumpkin,x,base);
    if(t>=19&&t<42)message(g,50,"BOO!","",gold);
  } else if(id==4) {
    // Run in, double hop, turn, run away.
    const int x=363-rise(t,18,111)+rise(t-43,16,114);
    const int feet=(t<18||t>43)?((t%4<2)?1:-1):0;
    const int y=205-arc(t-18,10,24)-arc(t-30,8,16)-(feet?t%3:0);
    sprite(g,turkey,x,y,bird,feet,t>=43);
    if(t>=16&&t<43)message(g,58,"GOBBLE!","",gold);
    if(t>=20&&t<=39)heart(g,226,102+wave(t),2,red);
  } else if(id==5 || id==7) {
    const bool gift=id==5;
    const int x=259+((t>=7&&t<17)?wave(t*3):0);
    const int y=206+69-rise(t,8,69)+out-arc(t-8,7,6);
    const int f=t-16;
    if(f>0) {
      const int height=rise(f,10,50)-rise(f-29,9,50);
      const int spring=arc(f,13,25)+arc(f-15,8,10)+arc(f-23,6,5);
      const int base=y+(gift?34:26)-height-spring;
      sprite(g,gift?snowpal:chick,x,base,whole,0,false,y-19);
      if(t>=26&&t<=45) {
        message(g,48,gift?"MERRY":"HAPPY",gift?"XMAS!":"EASTER",gift?aqua:pink);
        star(g,x-33,110+wave(t),3,gold);star(g,x+34,132+wave(t),3,ice);
        if(t>=28&&t<42)heart(g,223,149-(t-28),2,pink);
      }
    }
    const Sprite& item=gift?present:egg;
    sprite(g,item,x,y,gift?box:shellBase);
    // Give the lid a real trajectory out of the frame. The visitor lands
    // in the base and tucks away when the box leaves the stage.
    if(f<14)sprite(g,item,x+clip(f,0,14)*7,y-arc(f,16,95),gift?lid:shellTop);
  } else if(id==6) {
    if(t<30) {
      char digit[]={(char)('3'-t/10),0};
      int y=60-arc(t%10,9,11);
      type(g,243,y,digit,gold,7,2);
      star(g,233,y+32,3,ice);star(g,287,y+13,3,ice);
    } else if(t>35)message(g,136,"HAPPY","NEW YEAR",gold);
  } else if(id==8) {
    if(t<11) {
      int base=208-(t*t*118)/121;
      sprite(g,rocket,259,base);
      for(int k=0;k<25;k++) {
        int w=1+(24-k)/7;
        span(g,259-w+wave(k+t)/2,base+k,2*w,k<6?ice:k<14?gold:red);
      }
    }
    if(t>=24&&t<52)message(g,152,"HAPPY","4TH!",red);
  }
}
} } // namespace warrencompanion::party
