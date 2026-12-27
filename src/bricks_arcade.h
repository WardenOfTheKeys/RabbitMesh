// Burrow Breaker for the 320 x 240 RabbitMesh handhelds. The scene data
// stays in warren.cpp. Everything here draws directly to the existing canvas.
#pragma once
#include "rabbitmesh_ui.h"
#include "bricks_draw.h"
#if RM_SYSTEM_UI
namespace rmface {
void arena(lgfx::LovyanGFX&,const Theme&,uint16_t*,bool);
void hostRabbit(lgfx::LovyanGFX&,const Theme&,uint32_t);
}
namespace bricks { namespace arcade {
using namespace rmtools;
constexpr C ink=rgb565(0x06081a);
struct Style : Ink {
  C first,second,third,chrome;
  int id;
  explicit Style(const Theme&t):Ink(t) {
    id=rabbitScene(t.scene)?t.scene-SCENE_NEONRABBIT:0;
    // The accent follows the chosen rabbit. Two contrasting rack colours keep
    // the silhouette of levels such as Carrot clear in every palette.
    static constexpr C colors[][3]={
      {rgb565(0x11e5fd),rgb565(0xb35bff),rgb565(0xffad30)},
      {rgb565(0xff3558),rgb565(0xb37bff),rgb565(0xff8a39)},
      {rgb565(0x31caff),rgb565(0x6e80ff),rgb565(0x59f3c9)},
      {rgb565(0xff912c),rgb565(0xba65ff),rgb565(0x8deb43)},
      {rgb565(0xffbb46),rgb565(0xe7554a),rgb565(0x60d5bc)},
      {rgb565(0x2ce5a2),rgb565(0xff4860),rgb565(0xffca56)},
      {rgb565(0xffd657),rgb565(0xff6ac5),rgb565(0x6aa8ff)},
      {rgb565(0x73edc5),rgb565(0xff85c6),rgb565(0xb797ff)},
      {rgb565(0xff476b),rgb565(0x529aff),rgb565(0xf4c058)}};
    first=colors[id][0];second=colors[id][1];third=colors[id][2];chrome=rgb565(0xd6e3fb);
  }
  C shade(int k) const {return k==K_CYAN?first:k==K_PURPLE?second:k==K_AMBER?third:chrome;}
};
struct Motion {
  bool cover=true,record=false;
  uint8_t pickup=0;
  uint32_t clock=0;
  uint16_t catchMs=0,impactMs=0,flashMs=0;
  float impactX=0;
  int cacheId=-1;
  struct Hit {int16_t x,y;uint16_t life;uint8_t value,kind;};
  Hit hit[MAX_BURSTS]{};
  int insert=0;
  void advance(const Game&gm,uint32_t dt){
    clock+=dt;
    auto fade=[&](uint16_t&v){ v=dt<v?v-dt:0; };
    fade(catchMs);fade(impactMs);fade(flashMs);
    for(auto&h:hit)fade(h.life);
    for(int i=0;i<gm.nburst;i++){
      const Burst&b=gm.burst[i];
      hit[insert]={(int16_t)b.x,(int16_t)b.y,340,b.points,b.kind};
      insert=(insert+1)%MAX_BURSTS;
    }
    if(gm.events & E_PADDLE){
      impactMs=180;
      impactX=gm.px;
      for(const auto&b:gm.ball)if(b.on && b.vy<0 && b.y>=PADDLE_Y-4)impactX=b.x;
    }
    if(gm.events & E_PICKUP){pickup=gm.collected;catchMs=1350;}
    if(gm.events & E_BRICK)flashMs=155;
    if(gm.events & E_LOST)catchMs=impactMs=0;
  }
};
// Draw a compact custom pixel alphabet. Keep the diagonals and counters
// large enough to read in both the marquee and the 30-pixel heads-up bar.
inline const uint16_t* letter(char c){
  static const char chars[]="BUROWEAK";
  static const uint16_t glyph[][10]={
    {252,254,231,231,254,254,231,231,254,252},
    {231,231,231,231,231,231,231,231,126,60},
    {252,254,231,231,254,252,252,238,231,231},
    {60,126,231,231,231,231,231,231,126,60},
    {1539,1539,1539,1635,1635,1779,1779,2047,990,396},
    {255,255,224,224,254,254,224,224,255,255},
    {60,126,231,231,231,255,255,231,231,231},
    {231,238,252,248,240,248,252,238,231,231}
  };
  const char* a=strchr(chars,c);
  return glyph[a?a-chars:0];
}
template<class G> inline void logo(G&g,int x,int y,bool lower,C accent,bool small,uint32_t ms){
  const char* str=lower?"BREAKER":"BURROW";
  const int h=small?10:lower?34:29,stroke=small?0:2;
  const int sx=small?(lower?5:14):lower?20:16;
  const int scale=small?(lower?4:9):lower?7:5;
  const int shine=((int)(ms%4400)/8)-70+(lower?15:0);
  const C shade=lower?accent:rgb565(0xb9cafa);
  const C top=mix(white,shade,lower?.36f:0);
  for(int layer=stroke;layer>=0;--layer){
    for(int row=0;row<h;row++){
      const int shift=(h-row-1)/(small?4:3);
      C col=shade;
      if(layer==2)col=ink;
      else if(layer==1)col=mix(ink,shade,.38f);
      else if(!small){
        if(row==0 || row==h/2-1)col=white;
        else if(row<h/2)col=mix(top,shade,.90f*row/h);
        else col=mix(shade,ink,.46f*(row-h/2)/(h/2));
        if(row==h-1)col=mix(shade,white,.16f);
      }else if(!lower)col=white;
      int offset=0;
      for(const char* it=str;*it;it++){
        const int width=*it=='W'?11:8;
        int mask=letter(*it)[10*row/h];
        int bit=1<<(width-1);
        for(int a=0;a<width;){
          if(!(mask&(bit>>a))){++a;continue;}
          int u=a;
          do ++a;while(a<width && (mask&(bit>>a)));
          const int start=x+shift+(offset+u)*sx/scale;
          const int end=x+shift+(offset+a)*sx/scale;
          if(layer==2)g.fillRect(start-1,y+row-1,end-start+3,7,col);
          else if(layer==1)g.drawFastHLine(start,y+row+3,end-start,col);
          else{
            g.drawFastHLine(start,y+row,end-start,col);
            int shineX=shine-row/2;
            if(!small && shineX<end && shineX+7>start){
              int first=hi(shineX,start);
              g.drawFastHLine(first,y+row,lo(end,shineX+7)-first,mix(col,white,.56f));
            }
          }
        }
        offset+=width+1;
      }
    }
  }
}
template<class G> inline void cup(G&g,int x,int y,C c){
  g.drawRect(x,y+2,15,5,c);g.fillRect(x+3,y,9,7,c);g.fillRect(x+4,y+7,7,2,c);
  g.fillRect(x+6,y+9,3,4,c);g.fillRect(x+3,y+12,9,2,c);g.drawFastVLine(x+4,y+1,4,white);
}
template<class G> inline void keyHint(G&g,int x,int y,int w,const char*key,const char*label,C color,C bg){
  int k=length(Tag,key)+10;
  box(g,x,y,k,15,mix(bg,color,.18f));
  type(g,x,y+3,k,Tag,key,color,mix(bg,color,.18f),Centre);
  type(g,x+k+5,y+3,w-k-5,Text,label,white,bg);
}
template<class G> inline void marquee(G&g,const Theme&t,const Style&p,const Motion&s,uint32_t best){
  rmface::hostRabbit(g,t,s.clock);
  g.fillRect(0,0,320,16,ink);
  g.drawFastHLine(0,16,320,p.line);
  for(int i=0;i<3;i++)g.fillRect(10+i*4,9-i*2,2,3+2*i,p.accent);
  type(g,26,4,148,Tag,"RabbitMesh",p.accent,ink);
  static const char*names[]={"NEON RABBIT","RED TEAM","BLUE TEAM","HALLOWEEN","THANKSGIVING",
                              "CHRISTMAS","NEW YEAR","EASTER","4TH OF JULY"};
  type(g,102,4,89,Tag,"ARCADE",fog,ink);
  type(g,180,4,130,Tag,names[p.id],p.accent,ink,Right);
  logo(g,12,37,false,p.first,false,s.clock);
  logo(g,12,75,true,p.first,false,s.clock);
  for(int i=0;i<4;i++)for(int j=0;j<4;j++)g.drawFastHLine(17+i*7-j,121+j,4,p.second);
  g.drawFastHLine(47,122,139,mix(p.second,ink,.35f));
  g.drawFastHLine(49+(s.clock/22)%123,122,11,white);
  cup(g,24,136,gold);
  type(g,48,139,43,Tag,"BEST",gold,ink);
  char a[24];snprintf(a,sizeof a,"%06lu",(unsigned long)best);
  number(g,96,136,93,a,white,ink);
  box(g,16,166,171,34,mix(p.first,ink,.63f));
  box(g,16,163,171,33,p.first);
  g.drawFastHLine(20,164,163,mix(p.first,white,.65f));
  const int dx=(s.clock/270)%2;
  for(int i=0;i<7;i++)g.drawFastVLine(31+i+dx,173+i,13-2*i,ink);
  type(g,46,174,46,Head,"PLAY",ink,p.first);
  type(g,90,175,86,Tag,keypad?"CENTER":"TAP / CLICK",ink,p.first,Right);
  g.fillRect(0,218,320,22,ink);g.drawFastHLine(0,218,320,p.line);
  keyHint(g,6,222,121,keypad?"Left / right":"Roll / drag","Move",p.accent,ink);
  keyHint(g,139,222,85,"P","Pause",p.accent,ink);
  keyHint(g,232,222,85,"S","Sound",p.accent,ink);
}
// Soft moving background cues have a strict brightness ceiling on the playing field.
template<class G> inline void weather(G&g,const Style&p,uint32_t ms){
  const unsigned k=ms/90;
  const C c=mix(ink,p.first,.31f),a=mix(ink,p.second,.39f);
  if(p.id==1 || p.id==2){
    for(int side=0;side<2;side++)for(int i=0;i<6;i++){
      int x=side?271:24,y=113+i*11;
      if(p.id==1){
        if((k+i+side*2)%7<3)g.fillRect(x+(i%2)*9,y,6,2,c);
      } else g.drawFastVLine(x+(k+3*i)%23,y,5,c);
    }
  }else if(p.id==6 || p.id==8){
    for(int i=0;i<2;i++){
      int d=(k+10*i)%20;
      if(d>15)continue;
      for(int sign=-1;sign<=1;sign+=2){
        for(int axis=-1;axis<=1;axis++){
          g.fillRect((i?261:70)+sign*d,116+axis*d,2,1,i?c:a);
          g.fillRect((i?261:70)+axis*d,116+sign*d,2,1,i?c:a);
        }
      }
    }
  }else{
    for(unsigned j=0;j<20;j++){
      int x=14+(j*59+(p.id==0?0:k))%292,y=61+(j*41+k*(p.id==0?5:j%2+1))%137;
      if(p.id==0)g.drawFastVLine(x,y,4,a);
      else if(p.id==5)g.fillRect(x,y,1+j%2,1+j%2,mix(ink,white,.29f));
      else if(p.id==3){
        if(j%2)g.drawFastHLine(x,y,3,c);
        else g.drawFastVLine(x,y,2,a);
      }else{g.drawFastHLine(x,y,3,p.id==4?c:a);g.drawPixel(x+1,y+1,c);}
    }
  }
}
// RGB565 rack textures are built once on a scene change. In play, each draw
// is one small blit and a few indicator pixels. The single game view owns them.
struct Racks {
  uint16_t pixels[5][BW*BH];
  int loaded=-1;
  void build(const Style& p){
    if(loaded==p.id)return;
    loaded=p.id;
    for(int k=0;k<5;k++){
      C shade=p.shade(k+1);
      if(k==4)shade=rgb565(0x9ba1c3);
      C bright=mix(shade,white,.62f),base=mix(ink,shade,.5f),deep=mix(ink,shade,.21f);
      auto put=[&](int x,int y,C color){pixels[k][BW*y+x]=(color>>8)|(color<<8);};
      // Chamfered faceplates. Each server has its own hardware, so the
      // different families are recognisable even with muted colours.
      C lip=mix(shade,white,.33f),slate=mix(base,ink,.24f);
      for(int y=0;y<BH;y++)for(int x=0;x<BW;x++){
        int side=lo(x,BW-1-x);
        C c=shade;
        if(side==0)c=y<2||y>9?ink:y<9?base:deep;
        else if(y==0)c=side==1?base:(x<12||x>29)?bright:lip;
        else if(y==11)c=side<2?ink:deep;
        else if(y==10)c=slate;
        else if(x==1)c=y<8?lip:base;
        else if(x==34)c=deep;
        else if(k<3){
          c=y<3?shade:y<6?mix(shade,base,.28f):y<9?base:mix(base,shade,.42f);
          if(x>=4 && x<=19){
            // Slotted drive, gated vents and diagonal cooling fins.
            if(y==3 || y==7)c=slate;
            if(y==8)c=mix(shade,base,.4f);
            if(y>=4 && y<=7){
              if(k==0)c=y==4?deep:ink;
              if(k==1)c=(x-4)%4<2?deep:base;
              if(k==2)c=((x+y/2)%5<2)?slate:mix(shade,base,.66f);
            }
            if(k==0 && y==6 && x>5 && x<18)c=mix(base,shade,.44f);
          }
          if(x>=22 && x<=32 && y>=3 && y<=8)c=y==8?base:y==3?slate:deep;
          if(x==2 && y==2)c=white;
        }else{
          // Recessed rivets, brushed steel, chamfered corners.
          c=y<3?lip:y<7?shade:y==9?base:mix(base,shade,.6f);
          if(side<6)c=side==5?base:side==4?bright:slate;
          if(side==2||side==3){
            if(y==3||y==7)c=ink;
            if(y==4||y==8)c=lip;
          }
          if(side>=6 && y<=8 && y>1){
            if((x+y>=12 && x+y<=14) || (x+y==17) || (x+y>=26 && x+y<30))c=mix(c,white,.56f);
            if(y==2||y==8)c=y==2?bright:mix(slate,shade,.67f);
          }
        }
        put(x,y,c);
      }
      if(k==4){
        static const int8_t crack[]={12,13,14,15,17,16,15,16,18,19,20,21};
        for(int y=0;y<BH;y++){
          put(crack[y],y,ink);put(crack[y]+1,y,ink);
          put(crack[y]+2,y,white);if(y>3 && y<8)put(28-2*y,y,ink);
        }
      }
    }
  }
  template<class G> void paint(G&g,const Style&p,const Game&gm,uint32_t ms){
    build(p);
    for(int r=0;r<ROWS;r++)for(int c=0;c<COLS;c++){
      if(!gm.hp[r][c])continue;
      const int k=gm.kind[r][c]==K_STEEL?(gm.hp[r][c]==2?3:4):gm.kind[r][c]-1;
      const int x=Game::brickX(c),y=Game::brickY(r);
      g.pushImage(x,y,BW,BH,(const lgfx::swap565_t*)pixels[k],lgfx::swap565_t(A::KEY));
      if(k<3){
        const int sweep=(ms/125+c+3*r)%8;
        for(int j=0;j<3;j++)g.fillRect(x+23+j*3,y+5,2,2,sweep==j?white:p.shade(k+1));
      }
    }
  }
};
template<class G> inline void border(G&g,const Style&p,uint32_t ms){
  for(int i=0;i<2;i++){
    C c=i?p.second:p.first;
    const int sign=i?-1:1;
    auto x=[&](int n){return i?319-n:n;};
    auto bar=[&](int a,int y,int n,int h,C color){g.fillRect(i?320-a-n:a,y,n,h,color);};
    g.fillRect(i?312:0,30,i?8:10,188,ink);
    const C dark=mix(ink,c,.22f),mid=mix(ink,c,.50f);
    for(int j=0;j<3;j++){
      const int y=32+j*62;
      for(int d=0;d<4;d++){
        g.drawPixel(x(7-d),y+d,mid);
        g.drawPixel(x(7-d),y+56-d,mid);
      }
      g.drawFastVLine(x(3),y+4,49,mid);
      g.drawFastVLine(x(5),y+4,49,dark);
      for(int a=0;a<2;a++){
        const int v=y+10+31*a;
        bar(1,v,6,9,dark);
        bar(2,v+1,4,7,ink);
        const bool bright=(int)((ms/210)%6)==(i?2*j+a:5-2*j-a);
        bar(3,v+2,2,5,bright?c:mid);
        if(bright)bar(3,v+2,2,1,white);
      }
      for(int n=0;n<3;n++){
        const int yy=y+25+4*n;
        g.drawFastHLine(x(1)-(i?1:0),yy,2,dark);
        g.drawPixel(x(1)+sign,yy+1,mid);
      }
      bar(5,y+58,3,2,dark);
    }
  }
}
template<class G> inline void top(G&g,const Theme&t,const Style&p,const Motion&s,const Game&gm){
  g.fillRect(0,0,320,30,ink);g.drawFastHLine(0,30,320,p.line);
  rmface::portrait(g,t,4,1,28,28,s.clock);
  logo(g,32,4,false,p.first,true,s.clock);
  logo(g,33,16,true,p.first,true,s.clock);
  g.drawFastVLine(125,6,17,p.line);
  char buf[24];snprintf(buf,sizeof buf,"%06lu",(unsigned long)gm.score);
  number(g,136,8,93,buf,s.flashMs?gold:white,ink);
  g.pushImage(236,6,A::EARS_W,A::EARS_H,(const lgfx::swap565_t*)A::EARS,lgfx::swap565_t(A::KEY));
  snprintf(buf,sizeof buf,"x%u",(unsigned)gm.lives);
  type(g,257,9,25,Head,buf,p.accent,ink);
  if(gm.state==CLEARED || gm.state==OVER){cup(g,294,8,gold);return;}
  box(g,286,3,30,24,p.active);
  if(gm.state==PAUSED || gm.state==SERVE){
    for(int i=0;i<7;i++)g.drawFastVLine(298+i,8+i,13-2*i,p.accent);
  }else{g.fillRect(296,9,3,12,p.accent);g.fillRect(303,9,3,12,p.accent);}
}
template<class G> inline void bottom(G&g,const Style&p,const Game&gm,const Motion&s,uint32_t best){
  g.fillRect(0,219,320,21,ink);
  unsigned total=0;
  for(const auto& row:gm.kind)for(uint8_t k:row)if(k)total++;
  rail(g,0,218,320,2,p.first,p.line,total-gm.left,total);
  char buf[42];
  snprintf(buf,sizeof buf,"%02u",(unsigned)gm.level+1);
  box(g,4,222,26,16,p.active);
  type(g,4,226,26,Tag,buf,p.accent,p.active,Centre);
  type(g,36,226,105,Tag,gm.lvl().name,white,ink);
  if(s.catchMs){
    const char* text[]={"","WIDE","MULTI","SLOW","+1 LIFE"};
    type(g,139,226,86,Tag,text[s.pickup%5],gold,ink,Centre);
  }else if(gm.state==OVER && gm.bestChain>1){
    snprintf(buf,sizeof buf,"%u CHAIN",(unsigned)gm.bestChain);
    type(g,139,226,86,Tag,buf,gold,ink,Centre);
  }else if(gm.chain>=2 && gm.state!=CLEARED){
    snprintf(buf,sizeof buf,"COMBO x%u",gm.multiplier());
    type(g,139,226,86,Tag,buf,gold,ink,Centre);
  }else{
    snprintf(buf,sizeof buf,"%u LEFT",(unsigned)gm.left);
    type(g,139,226,86,Tag,buf,fog,ink,Centre);
  }
  int x=313;
  if((gm.wideS>0||gm.slowS>0) && gm.state==PLAY){
    for(int i=0;i<2;i++){
      float n=i?gm.slowS:gm.wideS;
      if(n<=0)continue;
      C c=i?rose:mint;
      snprintf(buf,sizeof buf,"%s%u",i?"S":"W",(unsigned)ceilf(n));
      type(g,x-32,224,32,Tag,buf,c,ink,Centre);
      rail(g,x-32,235,32,2,c,p.line,(uint32_t)(100*n),i?1000:1500);x-=41;
    }
  }else{
    snprintf(buf,sizeof buf,"BEST %lu",(unsigned long)(best>gm.score?best:gm.score));
    type(g,226,226,87,Tag,buf,p.accent,ink,Right);
  }
}
// Compact hand-drawn sprites. One source pixel is one native LCD pixel.
// Opaque outlines separate these from both the city signs and the snow.
template<class G> inline void hover(G&g,const Style&p,int l,int w,const Motion&s,bool slow){
  const C hot=slow?rose:p.first;
  const C alloy=mix(p.chrome,p.second,.24f),mid=mix(ink,alloy,.49f);
  const C pal[]={ink,rgb565(0x171134),mid,alloy,white,rgb565(0xcf478e),rose};
  static const char* ear[]={
    " 00      ","03300    ","044430   ","0346630  ","03456630 "," 03556630",
    " 03455630","  0345530","  0234430","   023320","   023320","    0330 "};
  const int y=PADDLE_Y;
  for(int i=0;i<2;i++){
    const int a=i?l+w-5:l+4,d=i?-1:1;
    for(int r=0;r<12;r++)for(int col=0;col<9;col++){
      char j=ear[r][col];
      if(j!=' ')g.drawPixel(a+d*col,y-12+r,pal[j-'0']);
    }
    // Twin ion jets under the end caps.
    int u=i?l+w-11:l+4;
    g.fillRect(u,y+6,7,3,ink);
    g.drawFastHLine(u+1,y+7,5,p.second);
    g.drawFastHLine(u+2,y+8,3,white);
    if((s.clock/90+i)%3)g.drawFastHLine(u+2,y+9,3,hot);
  }
  g.fillRect(l-1,y+1,w+2,5,ink);
  g.fillRect(l+1,y-1,w-2,8,ink);
  g.drawFastHLine(l+8,y-1,5,alloy);
  g.drawFastHLine(l+w-13,y-1,5,alloy);
  g.drawFastHLine(l+2,y,w-4,white);
  g.fillRect(l+1,y+1,w-2,2,hot);
  g.drawFastHLine(l+2,y+3,w-4,mix(hot,ink,.52f));
  g.drawFastHLine(l+6,y+5,w-12,mid);
  for(int i=0;i<2;i++){
    int x=i?l+w-9:l;
    g.drawFastHLine(x+1,y+1,7,alloy);
    g.drawFastHLine(x,y+2,9,white);
    g.drawFastHLine(x,y+3,9,mid);
    g.drawFastHLine(x+1,y+4,7,alloy);
    g.drawFastHLine(x+2,y+5,5,p.second);
  }
  int led=(s.clock/36)%(w-19);
  g.drawFastHLine(l+9+led,y+1,3,white);
  g.drawFastHLine(l+w/2-4,y+5,9,p.second);
  g.drawFastHLine(l+w/2-1,y+5,3,white);
}
template<class G> inline void carrot(G&g,int x,int y,int kind,uint32_t ms){
  static const char* spr[]={
    "      00  000","   0003200220","  0220210230 ","  033223330  ",
    "   00113000  ","   05566100  ","  056665510  ","  065554410  ",
    "  054445510  "," 055555410   "," 06554410    "," 0544510     ",
    " 044510      "," 05510       "," 0410        "," 010         "," 0           "};
  static constexpr C pal[]={ink,rgb565(0xae3928),rgb565(0x9ffc36),rgb565(0x24bc70),
    rgb565(0xee5c17),rgb565(0xff9f17),rgb565(0xffed98)};
  const C c=kind==D_LIFE?coral:kind==D_SLOW?rose:kind==D_MULTI?gold:mint;
  const char*label[]={"","W","M","S","+"};
  const int u=x<288?x+7:x-22;
  for(int i=0;i<3;i++)g.fillRect(x-1,y-13-3*i+(ms/70)%3,2,2,mix(c,ink,.27f*(i+1)));
  for(int v=0;v<17;v++)for(int a=0;a<13;a++){
    char q=spr[v][a];
    if(q!=' ')g.drawPixel(x-6+a,y-9+v,pal[q-'0']);
  }
  box(g,u,y-7,15,15,c);
  box(g,u+1,y-6,13,13,ink);
  type(g,u,y-4,15,Tag,label[kind],c,ink,Centre);
}
template<class G> inline void comet(G&g,const Ball&b,C hue,bool serving){
  int x=(int)lroundf(b.x),y=(int)lroundf(b.y);
  if(!serving){
    for(int i=TRAIL-1;i>=0;i--){
      int u=(int)lroundf(b.tx[i]),v=(int)lroundf(b.ty[i]),d=i<5?2:i<10?1:0;
      C tone=mix(ink,hue,float(TRAIL-i)/(TRAIL+2));
      if(d)g.fillRect(u-d,v-d,2*d+1,2*d+1,mix(tone,ink,.37f));
      g.drawFastVLine(u,v-d/2,1+d,d==2?mix(tone,white,.24f):tone);
    }
  }
  // Jewel-like rim, bright 7 px centre and optional impact sparkle.
  g.fillCircle(x,y,5,ink);
  g.fillCircle(x,y,4,hue);
  g.fillCircle(x,y,3,white);
  g.drawFastHLine(x-2,y+2,5,mix(white,hue,.46f));
  g.drawFastHLine(x-1,y+3,3,mix(hue,ink,.23f));
  g.drawPixel(x-2,y-3,white);g.drawPixel(x-3,y-2,white);
}
template<class G> inline void objects(G&g,const Style&p,const Game&gm,const Sparks&sp,const Motion&s){
  for(const auto&q:sp.p)if(q.life>0 && q.y>=31 && q.y<216 && q.x>10 && q.x<310){
    const int a=q.life>.23f?2:1;
    C c=q.life>.50f?white:mix(ink,p.shade(q.kind),lo((int)(q.life*50),15)/15.f);
    g.fillRect((int)q.x,(int)q.y,a,a,c);
  }
  const bool finished=gm.state==CLEARED || gm.state==OVER;
  if(!finished)for(const auto&h:s.hit)if(h.life){
    const C color=p.shade(h.kind);
    if(h.life>278){
      // A thin double flash at the edges of the vacated cell.
      const int w=hi(2,((int)h.life-278)*17/62);
      for(int j=-1;j<=1;j+=2){
        g.drawFastHLine(h.x-w,h.y+j*4,2*w,color);
        g.drawFastHLine(h.x-w/2,h.y+j*4,hi(1,w),white);
      }
    }else if(h.value){
      char text[8];snprintf(text,sizeof text,"+%u",(unsigned)h.value);
      const C lit=h.value>25?gold:mix(white,color,.36f);
      type(g,h.x-17,h.y-4,34,Tag,text,h.life>74?lit:mix(ink,lit,h.life/74.f),ink,Centre);
    }
  }
  if(!finished)for(const auto&f:gm.drop)if(f.kind && f.y<215)
    carrot(g,(int)f.x,(int)f.y,f.kind,s.clock);
  int l=(int)lroundf(gm.px-gm.paddleW()/2),w=(int)gm.paddleW();
  hover(g,p,l,w,s,gm.slowS>0);
  if(finished)return;
  if(s.impactMs){
    int x=bound((int)s.impactX,l+4,l+w-4),r=2+(180-s.impactMs)/8;
    g.drawFastHLine(hi(x-r,l+1),208,lo(l+w-1,x+r)-hi(x-r,l+1),white);
    for(int i=-1;i<=1;i+=2)g.drawFastHLine(bound(x+i*r,10,308),205-r/3,3,p.first);
  }
  for(const auto&b:gm.ball)if(b.on && b.y<216)
    comet(g,b,gm.chain>=2?gold:p.first,gm.state==SERVE);
}
// A brief celebration once the final server is gone. The star and
// confetti use the theme already in memory. No bitmap frames to store.
template<class G> inline void victory(G& g,const Style& p,float elapsed){
  const int t=(int)(elapsed*1000);
  const C colors[]={p.first,p.second,p.third,white};
  for(int i=0;i<58;i++){
    int x=17+(i*59+t/56)%286,y=34+t/(5+i%5)-(i*47)%156;
    if(y<34 || y>=214)continue;
    bool flat=(i+t/100)%2;
    g.fillRect(x,y,flat?3:1,flat?1:3,colors[i%4]);
  }
  for(int j=-1;j<=1;j++){
    const int x=160+j*32,y=(j?83:71)+(t/160)%2;
    if(t<(j==0?120:j==-1?280:440))continue;
    const int n=j?2:3;
    static const uint16_t star[]={16,16,56,511,254,124,124,238,198};
    for(int a=0;a<9;a++)for(int b=0;b<9;b++)if(star[a]&(256>>b)){
      g.fillRect(x+(b-4)*n,y+a*n+2,n,n,rgb565(0xb74c1b));
      g.fillRect(x+(b-4)*n,y+a*n,n,n,a==3 || (b==4 && a<=2)?white:a<=4?rgb565(0xffea5b):gold);
    }
    if((t/120+j)%4==0){
      g.drawFastHLine(x+5*n-2,y-2,5,white);
      g.drawFastVLine(x+5*n,y-4,5,white);
    }
  }
}
template<class G> inline void prompts(G&g,const Theme&t,const Style&p,const Motion&s,const Game&gm,uint32_t best,bool sound){
  if(gm.state==PLAY)return;
  if(gm.state==SERVE){
    float angle=gm.launchRadians();
    const float origin=gm.ball[0].x;
    const float y=gm.ball[0].y;
    for(int i=0;i<12;i++){
      float dist=10+7*i+(s.clock/60)%7;
      int x=(int)lroundf(origin+dist*sinf(angle)),v=(int)lroundf(y-dist*cosf(angle));
      if(x<=L_WALL+3 || x>=R_WALL-3 || v<121)break;
      g.fillRect(x-1,v-1,2,2,mix(p.first,white,i*.04f));
    }
    // Put the serve hint beside the path, so aiming never hides the packet.
    int x=origin+60*sinf(angle)<160?183:11;
    rmtools::panel(g,x,127,126,49,p.accent,p.bg);
    type(g,x+3,135,120,Tag,gm.lives==1?"LAST LIFE":"READY",p.accent,p.bg,Centre);
    type(g,x+3,148,120,Tag,keypad?"Center to launch":"Tap or click",white,p.bg,Centre);
    type(g,x+3,161,120,Text,keypad?"Up / down to aim":"Roll up/down to aim",fog,p.bg,Centre);
    return;
  }
  const bool paused=gm.state==PAUSED, win=gm.state==CLEARED;
  if(win)victory(g,p,gm.stateS);
  const C accent=win?mint:paused?p.first:s.record?gold:coral;
  const int y=119;
  rmtools::panel(g,40,y,240,77,accent,p.bg,true);
  g.fillRect(46,y+4,228,1,mix(p.bg,accent,.37f));
  rmface::portrait(g,t,47,y+10,46,56,s.clock);
  g.drawFastVLine(99,y+14,49,p.line);
  const char*titleText=paused?"PAUSED":win?"LEVEL CLEAR":s.record?"NEW BEST":"GAME OVER";
  type(g,104,y+12,168,Head,titleText,accent,p.bg,Centre);
  char buf[60];
  if(paused){
    snprintf(buf,sizeof buf,"S  Sound %s     Back  Quit",sound?"on":"off");
  }else if(win){
    snprintf(buf,sizeof buf,"+%u    Next   %s",100u*(gm.level+1),LEVELS[(gm.level+1)%NLEVELS].name);
  }else{
    if(s.record)snprintf(buf,sizeof buf,"%lu points",(unsigned long)gm.score);
    else snprintf(buf,sizeof buf,"%lu pts    Best %lu",(unsigned long)gm.score,(unsigned long)best);
  }
  type(g,104,y+32,168,Text,buf,white,p.bg,Centre);
  if(win){
    rail(g,120,y+55,135,4,accent,p.line,(unsigned)(gm.stateS*1000),1600);
  }else{
    box(g,112,y+47,153,20,mix(p.bg,accent,.18f));
    const char*prompt=paused?(keypad?"Center to resume":"Tap or click to resume"):
      (keypad?"Center to retry":"Tap or click to retry");
    type(g,114,y+53,149,Tag,prompt,accent,mix(p.bg,accent,.18f),Centre);
  }
}
template<class G> inline void frame(G&g,const Theme&t,Motion&s,const Game&gm,const Sparks&sp,
                                    uint16_t* cache,uint32_t best,bool sound){
  Style p(t);
  const int key=2*p.id+(s.cover?1:0);
  if(!cache || s.cacheId!=key){
    rmface::arena(g,t,cache,s.cover);
    s.cacheId=key;
  }
  if(cache)g.pushImage(0,0,320,240,(const lgfx::swap565_t*)cache,lgfx::swap565_t(0xffff));
  if(s.cover){marquee(g,t,p,s,best);return;}
  weather(g,p,s.clock);
  border(g,p,s.clock);
  static Racks wall;
  wall.paint(g,p,gm,s.clock);
  objects(g,p,gm,sp,s);
  prompts(g,t,p,s,gm,best,sound);
  top(g,t,p,s,gm);
  bottom(g,p,gm,s,best);
}
} } // namespace bricks::arcade
#endif
