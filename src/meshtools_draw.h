// RabbitMesh | 320 x 240. Passive presentation only. Include from the existing tool view.
#pragma once
#include <math.h>
#include <initializer_list>
#include "meshtools_model.h"
#include "rabbitmesh_ui.h"
#if RM_SYSTEM_UI
#include "meshtools_atlas.h"
namespace meshui {
using GX = lgfx::LovyanGFX;
constexpr int WATCH_ROWS=4, ROLL_ROWS=6, HOG_ROWS=4;
namespace ink {
using namespace rmtools;
using rmui::label;
constexpr C black=rgb565(0x070419), snow=rgb565(0xfff9f5), orange=rgb565(0xff9538);
inline int skin(const Theme&t){
  int id=(int)t.scene-SCENE_NEONRABBIT;
  return id>=0 && id<art::skins?id:0;
}
inline int phase(uint32_t ms){return (ms/260u)%6;}
inline int run(const uint8_t*& ptr,int &index){
  uint8_t b=*ptr++; index=b&31; return b>=224?8+*ptr++:1+(b>>5);
}
// One 320-pixel scanline. Art was sampled in 2 x 2 blocks, with a second
// sparse layer for highlights. Fade toward the text side in native RGB565.
inline void world(GX&g,const Theme&t,int y,int h,int src,int left,int right){
  const int id=skin(t);
  const C* col=art::paint+id*32;
  C scan[320];
  C* buf=scan; // Decode into the first half. Expand in reverse to avoid a second buffer.
  for(int j=0;j<h;j+=2){
    int k=id*88+((src+j)>>1);
    const uint8_t* pix=art::city+art::row[k];
    for(int x=0;x<160;){
      int n,sz=run(pix,n); for(int i=0;i<sz;i++)buf[x++]=col[n];
    }
    const uint8_t* q=art::highlights+art::hrow[k];
    while(*q!=255){
      for(int i=0;i<q[1];++i)buf[q[0]+i]=art::light[3*id+q[2]];
      q+=3;
    }
    for(int i=159;i>=0;--i){
      int d=left>0?2*i-left:right>0?right-2*i:48;
      C v=d<=0?t.bg:d>=48?buf[i]:mix(t.bg,buf[i],d/48.f);
      scan[i*2]=scan[i*2+1]=C((v<<8)|(v>>8));
    }
    for(int n=0;n<2 && j+n<h;n++)
      g.pushImage(0,y+j+n,320,1,(const lgfx::swap565_t*)scan,lgfx::swap565_t(0x0100));
  }
}
// Exact 88 px figure, including the supplied visor. No disconnected head layer.
inline void thumper(GX&g,const Theme&t,int x,int y,int h){
  const C* col=art::fur+skin(t)*art::stride;
  const uint8_t* ptr=art::coat;
  for(int j=0;j<h && j<184;j++)for(int i=0;i<88;){
    int n,len=run(ptr,n);
    if(n)g.drawFastHLine(x+i,y+j,len,col[n]);
    i+=len;
  }
}
inline void begin(GX&g,const Theme&t,const char* name,const char* fact){
  rmui::header(g,t,name,fact);
  g.fillRect(0,42,320,176,t.bg);
}
inline void foot(GX&g,const Ink&p,const char* a,const char*b){
  g.fillRect(0,218,320,22,p.bar);
  g.drawFastHLine(0,218,320,p.line);
  int w=b&&*b?lo(138,length(Tag,b)):0;
  label(g,8,225,304-(w?w+5:0),Text,a,white,p.bar);
  if(w)label(g,312-w,225,w,Tag,b,p.accent,p.bar,Right);
}
inline int face(const char*s,int w,int f=Value){
  if(!rmui::printable(s))return Head;
  for(;f>Tag;f--){
    if(f==Text) continue;
    bool ok=true;
    for(auto q=s;*q;++q)if(*q!=' '&&!glyph(f,*q).w){ok=false;break;}
    if(ok&&length(f,s)<=w)return f;
  }
  return Tag;
}
inline void title(GX&g,int x,int cy,int w,const char*s,C c,C b,int maxF=Value,Align a=Left){
  int f=face(s,w,maxF);
  label(g,x,cy-cap(f)/2,w,f,s,c,b,a);
}
// Break at a word boundary, leaving the native label path in charge of UTF-8.
inline void lines(GX&g,int x,int cy,int w,const char*s,C c,C b,int f=Text){
  if(!*s)return;
  if(length(f,s)<=w || !rmui::printable(s)){ label(g,x,cy-4,w,f,s,c,b);return; }
  int at=0,n=0;
  for(int j=0;s[j] && j<55;j++){
    if(s[j]==' ')at=j;
    n+=advance(f,s[j]); if(n>w)break;
  }
  if(!at){label(g,x,cy-4,w,f,s,c,b);return;}
  char tmp[56];memcpy(tmp,s,at);tmp[at]=0;
  label(g,x,cy-11,w,f,tmp,c,b);label(g,x,cy+2,w,f,s+at+1,c,b);
}
inline void number(GX&g,int x,int cy,int w,const char*s,C c,C b,Align a=Left){
  title(g,x,cy,w,s,c,b,Big,a);
}
inline C row(GX&g,const Ink&p,int x,int y,int w,int h,bool sel,bool danger=false){
  C fill=sel?p.active:danger?mix(p.card,coral,.14f):p.card;
  panel(g,x,y,w,h,sel?p.accent:danger?coral:p.line,fill,sel);
  if(sel)g.fillRect(x+1,y+5,2,h-10,p.accent);
  return fill;
}
inline void pill(GX&g,int x,int y,int w,const char*s,C c,C b,bool solid=false){
  C v=solid?c:mix(b,c,.16f);
  box(g,x,y,w,16,v);type(g,x+2,y+4,w-4,Tag,s,solid?black:c,v,Centre);
}
inline void track(GX&g,int x,int y,int w,int part,int whole,C c,C b){
  g.fillRect(x,y,w,4,b);
  if(whole>0&&part>0){
    int k=bound((part*w+whole/2)/whole,1,w);
    g.fillRect(x,y,k,4,c);g.drawFastHLine(x,y,k,mix(c,white,.45f));
  }
}
inline void rail(GX&g,const Ink&p,int y,int h,int n,int first,int vis){
  if(n<=vis)return;
  g.fillRect(317,y,2,h,p.line);
  int z=h*vis/n, yy=(h-z)*bound(first,0,n-vis)/(n-vis);
  g.fillRect(317,y+yy,2,z,p.accent);
}
inline void star(GX&g,int x,int y,C c,int a){
  g.drawFastHLine(x-a,y,2*a+1,c);g.drawFastVLine(x,y-a,2*a+1,c);
  g.drawPixel(x,y,white);
}
inline void tick(GX&g,int x,int y,C c){
  for(int d=0;d<2;d++){
    g.drawLine(x,y+3+d,x+3,y+6+d,c);g.drawLine(x+3,y+6+d,x+9,y+d,c);
  }
}
inline void alarm(GX&g,int x,int y,C c){
  for(int i=0;i<13;++i)g.drawFastHLine(x+7-(i+1)/2,y+i,2*((i+1)/2)+2,c);
  g.fillRect(x+7,y+4,2,4,black); g.fillRect(x+7,y+9,2,2,black);
}
inline void point(GX&g,int x,int y,int dir,C c){
  for(int i=0;i<4;i++)g.drawFastVLine(x+dir*i,y+i,7-i*2,c);
}
inline void icon(GX&g,int x,int y,int which,C c){rmtools::toolIcon(g,x,y,which,c);}
} // ink
enum FieldInk { AntennaIcon, RepeaterIcon, RollIcon, CarrotIcon };
inline void fieldIcon(GX&g,int x,int y,FieldInk tool,uint16_t color){ink::icon(g,x,y,tool,color);}
namespace ink {
// A lattice tower made for the skyline. Silence has no moving radio waves.
inline void tower(GX&g,int x,int y,C c,int f,bool online,int beacon=0){
  C metal=rgb565(0x9180c8), shade=rgb565(0x473478), light=rgb565(0xe1d7ff);
  for(int d=0;d<=31;d++)g.drawFastHLine(x-3-d/5,y+15+d,7+2*(d/5),black);
  for(int dx=-1;dx<=1;dx+=2){
    for(int i=0;i<3;i++){
      int h=y+15+i*10,w=3+i*2;
      g.drawLine(x-dx*w,h,x+dx*(w+2),h+9,black);
      g.drawLine(x-dx*w,h+1,x+dx*(w+2),h+10,dx>0?metal:shade);
    }
    for(int i=0;i<33;i++){
      int d=3+i/5; g.drawFastHLine(x+dx*d-1,y+14+i,4,black);
      g.drawFastHLine(x+dx*d,y+14+i,2,dx>0?metal:light);
    }
  }
  for(int j=0;j<4;++j){
    int r=6+j*2;g.fillRect(x-r,y+14+j*10,2*r+1,3,black);
    g.drawFastHLine(x-r+1,y+14+j*10,2*r-1,metal);
    g.drawFastHLine(x-r+1,y+15+j*10,r-1,shade);
  }
  g.fillRect(x-2,y+5,5,10,black);g.fillRect(x,y+5,2,9,white);
  g.fillRect(x-17,y+47,35,3,black);g.drawFastHLine(x-16,y+47,33,c);
  for(int k=0;k<2;k++){
    int l=x+(k?10:-13);
    g.fillRect(l,y+18,4,10,black);g.fillRect(l+1,y+19,2,8,k?metal:light);
    g.drawFastHLine(k?x+5:x-10,y+21,6,black);g.drawFastHLine(k?x+5:x-10,y+22,6,metal);
  }
  if(online)for(int i=0;i<3;i++)for(int sign:{-1,1}){
    C a=online?mix(c,white,((f/2)==i)?.65f:.04f):rgb565(0x553350);
    int r=8+i*5,n=4+i*2;
    for(int j=-n;j<=n;j++){
      int dx=r-(j*j*5)/(n*n+4);
      g.fillRect(x+sign*dx-2,y+9+j,4,1,black);
      g.drawFastHLine(x+sign*dx-1,y+9+j,2,a);
    }
  }
  g.fillCircle(x,y+9,5,black);g.fillCircle(x,y+9,3,c);
  g.fillRect(x-1,y+8,2,2,white);
  if(!online){
    g.fillCircle(x,y+8,10,black);g.fillCircle(x,y+8,8,c);
    if(beacon==1){g.fillRect(x-4,y+4,3,9,black);g.fillRect(x+1,y+4,3,9,black);}
    else if(beacon==2){g.fillRect(x-1,y+7,3,3,black);}
    else {g.fillRect(x-1,y+3,3,7,black);g.fillRect(x-1,y+11,3,3,black);}
  }
}
inline void scene(GX&g,const Theme&t,int h,int fade,int f){
  world(g,t,42,h,6,fade,0);
  int id=skin(t);C c=id==0?rose:Ink(t).accent;
  int shift=f<4?f:6-f;
  star(g,fade+35,55,c,1+shift/2);star(g,309,42+h-11,c,2-shift/2);
  g.drawFastHLine(0,41+h,320,Ink(t).line);
}
inline void empty(GX&g,const Theme&t,const char*titleText,const char*says,const char*hint,int f){
  Ink p(t);
  world(g,t,42,176,0,0,154);
  thumper(g,t,19,48,170);
  star(g,14,92,p.accent,1+f%3);star(g,99,56,gold,2);
  title(g,125,86,188,titleText,p.accent,t.bg);
  lines(g,125,125,186,says,white,t.bg,Tag);
  lines(g,125,166,186,hint,fog,t.bg);
}

inline C stateColor(WatchState s){
  static constexpr C colors[]={fog,lilac,mint,coral,gold};return colors[s];
}
inline const char* stateText(WatchState s){
  static constexpr const char* names[]={"NEW","LEARNING","OK","QUIET","BACK"};return names[s];
}
inline void trace(GX&g,int x,int y,const uint8_t* a,C c,C bg){
  int peak=1;
  for(int i=0;i<24;i++)peak=hi(peak,a[i]);
  int last=0;
  for(int i=0;i<24;i++){
    int h=a[i] ? hi(1,(a[i]*13+peak/2)/peak) : 0;
    const int u=x+2*i;
    if(h)g.fillRect(u,y-h,2,h+1,mix(bg,c,.22f));
    if(i)g.drawLine(u-2,y-last,u,y-h,c);
    if(i==23)g.fillRect(u-1,y-h-1,3,3,c);
    last=h;
  }
}
inline void stat(GX&g,const Ink&p,int x,int y,const char*a,const char*b,C c=white){
  g.fillRect(x,y,154,25,p.card);
  int w=length(Tag,a);
  type(g,x+6,y+8,w,Tag,a,fog,p.card);
  title(g,x+11+w,y+12,137-w,b,c,p.card,Head,Right);
}
inline int item(int n,int start,int x,int y){
  if(x<4||x>=315||y<99||y>=215||start<0||(y-99)%29==28) return -1;
  int j=start+(y-99)/29;
  return j<n?j:-1;
}
} // ink
inline int watchHit(const WatchModel&m,int x,int y){return ink::item(m.n,m.first,x,y);}
inline int hogHit(const HogModel&m,int x,int y){return ink::item(m.n,m.first,x,y);}
inline void watch(GX&g,const Theme&t,const WatchModel&m,uint32_t ms){
  using namespace ink;
  Ink p(t); const int f=m.paused?0:phase(ms);
  char b[32];snprintf(b,sizeof b,"%d of %d up",m.up,m.n);
  begin(g,t,"Repeater watch",m.paused?"PAUSED":m.n?b:"");
  if(m.n<=0){
    empty(g,t,"Pick a repeater",m.says,m.hint,f);
    foot(g,p,"Back to Field","Only listens");return;
  }
  bool quiet=false;for(int j=0;j<m.n;j++)quiet|=m.rows[j].state==WATCH_QUIET;
  const C a=m.paused?gold:quiet?coral:m.up==m.n?mint:p.accent;
  scene(g,t,54,174,f);tower(g,265,45,a,f,!m.paused&&!quiet&&m.up>0,m.paused?1:m.up==0&&!quiet?2:0);
  
  if(length(Tag,m.says)>194)lines(g,9,56,205,m.says,a,p.bg,Tag);
  else title(g,9,57,194,m.says,a,t.bg);
  lines(g,10,81,200,m.hint,white,t.bg);
  for(int i=0;i<WATCH_ROWS && m.first+i<m.n;i++){
    int y=99+i*29,j=m.first+i;
    const auto&r=m.rows[j];
    C c=stateColor(r.state);
    bool sel=j==m.sel;
    C v=row(g,p,4,y,311,28,sel);
    if(r.state==WATCH_QUIET)alarm(g,10,y+7,c);
    else if(r.state==WATCH_OK)tick(g,13,y+10,c);
    else if(r.state==WATCH_BACK){
      g.drawLine(12,y+12,22,y+12,c);g.drawLine(12,y+13,22,y+13,c);
      g.fillRect(21,y+12,2,7,c); point(g,16,y+9,-1,c);
    }else if(r.state==WATCH_LEARNING)for(int k=0;k<3;k++)g.fillRect(12+5*k,y+15-3*k,3,3+3*k,c);
    else g.drawRect(13,y+10,9,9,c);
    label(g,32,y+4,140,Tag,r.name,sel?p.accent:white,v);
    label(g,32,y+16,140,Text,r.detail,fog,v);
    trace(g,179,y+20,r.hours,c,v);
    pill(g,235,y+6,73,stateText(r.state),c,v,r.state==WATCH_QUIET);
  }
  rail(g,p,99,115,m.n,m.first,WATCH_ROWS);
  foot(g,p,keypad?"Arrows pick   Center opens":"Tap a repeater for details",m.paused?"PAUSED":"Only listens");
}
inline void watchStory(GX&g,const Theme&t,const WatchStory&m,uint32_t ms){
  using namespace ink;
  Ink p(t);int f=phase(ms);
  C c=stateColor(m.row.state);
  begin(g,t,"Repeater watch",stateText(m.row.state));
  scene(g,t,56,166,f);tower(g,265,46,c,f,m.row.state!=WATCH_QUIET&&m.row.state!=WATCH_NEW,m.row.state==WATCH_NEW?2:0);
  title(g,9,57,183,m.row.name,white,p.bg);
  lines(g,9,80,183,m.says,c,p.bg,Tag);
  int peak=0;for(uint8_t n:m.row.hours)peak=hi(peak,n);const int maxv=hi(peak,1);
  g.fillRect(5,101,310,58,p.bar);
  type(g,10,106,130,Tag,"Heard per hour",white,p.bar);
  char scale[28];snprintf(scale,sizeof scale,"24 h    Peak %d",peak);
  type(g,166,106,143,Text,scale,fog,p.bar,Right);
  for(int i=0;i<3;i++)g.drawFastHLine(11,124+i*15,298,p.line);
  for(int j=0;j<24;j++){
    int v=m.row.hours[j],x=12+(j*288+11)/23;
    if(!v){g.drawFastHLine(x,154,9,c);continue;}
    int h=hi(2,(v*32+maxv/2)/maxv);
    g.fillRect(x,155-h,9,h,mix(p.card,p.accent,.43f));
    g.fillRect(x,155-h,9,2,p.accent);
  }
  stat(g,p,5,162,"Last",m.last,c);stat(g,p,161,162,"Usual",m.usual);
  stat(g,p,5,189,"Signal",m.signal);stat(g,p,161,189,"Quiet spells",m.gaps);
  foot(g,p,"Back to repeaters","Only listens");
}
namespace ink {
inline C mood(RollState s){
  static constexpr C colors[]={fog,lilac,blue,gold,mint,rose,coral};return colors[s];
}
inline const char* reply(RollState s){
  static constexpr const char* texts[]={"Not asked","Queued","Sent","Got it","OK","Replied","HELP"};return texts[s];
}
// Small group indicators. These represent replies, not alternate mascot heads.
inline void badge(GX&g,int x,int y,RollState state){
  C c=mood(state),shade=mix(black,c,.53f),b=state==ROLL_HELP?coral:snow;
  auto r=[&](int a,int j,int w,int h,C color){g.fillRect(x+a,y+j,w,h,color);};
  for(int d=0;d<2;d++){
    int u=d?13:5;
    if((state==ROLL_QUEUED&&d)||state==ROLL_IDLE||state==ROLL_GOT_IT){
      r(d?13:1,4,8,5,b);r(d?18:0,5,4,5,b);r(d?16:2,6,4,2,c);
      r(u,7,4,5,b);
    }else{
      if(state==ROLL_REPLIED||state==ROLL_SENT){
        r(u+(d?2:-2),1,4,6,b);r(u+(d?1:-1),2,3,6,c);
      }else{
        r(u+1,0,2,1,b);r(u,1,4,8,b);r(u+1,2,2,6,state==ROLL_HELP?snow:c);
      }
      r(u,6,4,6,b);
    }
  }
  r(5,9,12,15,shade);r(3,10,16,13,b);r(2,12,18,9,b);r(3,13,16,7,black);
  r(5,12,12,9,black);r(6,21,10,2,b);
  if(state==ROLL_OK){
    for(int i:{5,12}){r(i,16,1,2,c);r(i+1,15,2,2,c);r(i+3,16,1,2,c);}
    r(10,19,2,1,b);
  }else if(state==ROLL_HELP){
    r(10,13,2,5,snow);r(10,19,2,1,snow);r(0,10,2,2,coral);r(20,10,2,2,coral);
  }else if(state==ROLL_REPLIED){
    for(int d:{5,10,15})r(d,15,2,2,c);
    r(14,19,2,2,black);
  }else if(state==ROLL_SENT){
    for(int a:{6,11})for(int z=0;z<3;z++){r(a+z,14+z,2,1,c);r(a+z,18-z,2,1,c);}
  }else if(state==ROLL_GOT_IT){
    r(6,16,3,2,c);r(13,16,3,2,c);
    r(18,2,2,4,gold);r(18,7,2,2,gold);
  }else if(state==ROLL_IDLE){r(6,17,4,1,c);r(12,17,4,1,c);}
  else {r(6,15,2,4,c);r(14,15,2,4,c);r(10,19,2,1,b);}
}
// A sealed envelope with a check or an urgent message stamp.
inline void mail(GX&g,int x,int y,int f,bool urgent,bool all,bool opened=true){
  C paper=rgb565(0xf2ebff),side=rgb565(0xa399ee),shadow=rgb565(0x5d4895);
  auto r=[&](int i,int j,int w,int h,C c){g.fillRect(x+i,y+j,w,h,c);};
  const int drift=f<3?f:5-f;
  for(int i=0;i<3;i++)r(-12+3*i+drift,5+i*6,8+i*2,2,i==1?white:lilac);
  r(-2,0,41,24,black);r(0,-2,37,28,black);r(0,0,37,24,shadow);r(1,1,35,21,side);
  for(int i=0;i<=18;i++){
    int h=2*i/3;
    for(int z:{i,36-i}){
      r(z,h,1,4,shadow);r(z,0,1,h+1,paper);
      if(h<=10)r(z,20-h,1,h+2,paper);
    }
  }
  if(!opened&&!urgent)return;
  C c=urgent?coral:all?gold:mint;
  g.fillCircle(x+35,y+18,11,black);g.fillCircle(x+35,y+18,9,c);
  if(urgent){r(34,12,3,7,black);r(34,21,3,3,black);}
  else if(all)tick(g,x+30,y+14,black);
  else tick(g,x+30,y+14,black);
}
} // ink
inline int rollHit(const RollModel&m,int x,int y){
  if(x<4||x>=315||(x>=158&&x<162))return -1;
  bool r=x>=162;
  if(y>=187&&y<216)return *(r?m.right:m.left)?m.n+int(r):-1;
  if(y>=86&&y<185 && (y-86)%33<32){
    int k=m.first+2*((y-86)/33)+int(r);
    if(k>=0&&k<m.n)return k;
  }
  return -1;
}
inline void roll(GX&g,const Theme&t,const RollModel&m,uint32_t ms){
  using namespace ink;
  Ink p(t);int f=phase(ms);
  begin(g,t,"Roll call",m.when);
  if(m.n<=0) {
    world(g,t,42,143,0,0,155);thumper(g,t,21,47,138);
    title(g,125,83,184,"No group yet",p.accent,p.bg);
    lines(g,125,121,183,m.status,white,p.bg,Tag);
    if(m.someoneAsked)lines(g,125,156,183,"You were asked",gold,p.bg);
  }else{
    const bool all=m.ok==m.n && !m.help;
    scene(g,t,42,159,f);mail(g,245,50,f,m.help||m.someoneAsked,all,m.ok>0);
    if(all)for(int k=0;k<5;k++)star(g,k<2?206+15*k:294+(k-2)*8,49+(k*17+f*4)%26,k%2?gold:rose,2);
    C c=all?mint:white;
    title(g,9,57,m.help||m.someoneAsked?131:203,m.status,c,p.bg);
    if(m.help){char s[16];snprintf(s,sizeof s,"%d HELP",m.help);pill(g,145,49,64,s,coral,p.bg,true);}
    else if(m.someoneAsked)pill(g,143,49,70,"Your turn",gold,p.bg,true);
    track(g,10,74,195,m.ok,m.n,mint,p.line);
  }
  for(int i=0;i<ROLL_ROWS && m.first+i<m.n;i++){
    int j=m.first+i,x=(i%2)?162:4,y=86+i/2*33;bool selected=m.focus==j;
    const auto&r=m.rows[j];C col=mood(r.state);
    C v=row(g,p,x,y,x==4?154:153,32,selected,r.state==ROLL_HELP);
    badge(g,x+6,y+4,r.state);
    const char* tag=(r.state==ROLL_IDLE&&!m.asked)?"":reply(r.state);
    int w=*tag?length(Tag,tag)+8:0;
    label(g,x+33,y+5,112-w,Tag,r.name,white,v);
    if(r.state==ROLL_HELP)box(g,x+148-w,y+3,w,13,coral);
    type(g,x+148-w,y+5,w,Tag,tag,r.state==ROLL_HELP?black:col,r.state==ROLL_HELP?coral:v,Centre);
    label(g,x+33,y+18,114,Text,r.detail,r.state==ROLL_HELP?white:fog,v);
  }
  rail(g,p,86,98,m.n,m.first,ROLL_ROWS);
  for(int k=0;k<2;k++){
    int x=k?162:4,w=k?153:154;
    bool selected=m.focus==m.n+k;
    const char *s=k?m.right:m.left;if(!*s)continue;
    C b=selected?p.accent:p.card;
    panel(g,x,187,w,29,selected?p.accent:k&&m.someoneAsked?gold:p.line,b,selected);
    title(g,x+6,201,w-12,s,selected?black:white,b,Head,Centre);
  }
  foot(g,p,keypad?"Arrows pick   Center selects":"Tap to choose",m.someoneAsked?"You were asked":m.asked?"Your group":m.n?"Not asked":"");
}

namespace ink {
inline void whip(GX&g,int x,int base,int strength,C c,int f){
  int tip=base-19-bound(strength,0,100)*14/100;
  g.fillRect(x-2,tip,5,base-tip+20,black);
  g.fillRect(x-1,tip,2,base-tip+20,c);
  g.fillRect(x+1,tip,1,base-tip+20,mix(c,black,.53f));
  for(int j=0;j<3;++j){
    g.fillRect(x-3,base+1+j*4,7,4,black);
    g.fillRect(x-2,base+2+j*4,5,2,c);
  }
  g.fillCircle(x,tip,4,black);g.fillCircle(x,tip,3,c);
  g.fillRect(x-1,tip-1,2,2,snow);
  if(strength>0)for(int d:{-1,1}){
    for(int j=0;j<2;j++){
      int u=x+d*(7+j*3); C tone=f/2==j?white:c;
      g.fillRect(u-1,tip-2-j,3,5+j*2,black);
      g.drawFastVLine(u,tip-2-j,5+j*2,tone);
      for(int a:{1,-1})g.drawPixel(u-d,tip+a*(3+j),tone);
    }
  }
}
inline void cup(GX&g,int x,int y){
  constexpr C edge=rgb565(0xec761a),hiLight=rgb565(0xffee98);
  for(int j:{1,-1}){
    int u=x+j*9;g.drawRect(u-3,y+3,7,7,edge);g.drawRect(u-2,y+4,5,5,gold);
    g.fillRect(u-1,y+9,3,2,gold);
  }
  g.fillRect(x-2,y+13,5,8,edge);g.fillRect(x-1,y+13,2,8,gold);
  for(int j=0;j<14;j++){
    int w=7-(j<8?0:(j-7)/2);
    g.drawFastHLine(x-w,y+j,2*w+1,edge);g.drawFastHLine(x-w,y+j,w+4,gold);
    g.drawPixel(x-w+2,y+j,hiLight);
  }
  g.fillRect(x-8,y,17,2,hiLight);g.fillRect(x-5,y+19,11,2,gold);
  g.fillRect(x-8,y+21,17,3,edge);g.fillRect(x-7,y+21,15,1,hiLight);
}
inline void gpsGlyph(GX&g,int x,int y,C c,C b){
  g.fillCircle(x+7,y+7,6,c);g.fillCircle(x+7,y+7,4,b);
  for(int n:{0,11}){
    g.drawFastVLine(x+7,y+n,4,c);g.drawFastHLine(x+n,y+7,4,c);
  }
  g.fillRect(x+6,y+6,3,3,c);
}
}
inline int antennaHit(const AntennaModel&,int x,int y){
  if(y>=43&&y<71){if(x>=4&&x<158)return 0;if(x>=162&&x<316)return 1;}
  if(y>=74&&y<177){if(x>=4&&x<108)return 2;if(x>=212&&x<316)return 3;}
  return -1;
}
inline void antenna(GX&g,const Theme&t,const AntennaModel&m,uint32_t ms){
  using namespace ink;
  Ink p(t);int f=phase(ms);
  bool one=m.step==ANT_ONE,both=m.step==ANT_BOTH,busy=m.step==ANT_BUSY,running=m.step==ANT_RUNNING;
  char tmp[36];
  if(running)snprintf(tmp,sizeof tmp,"Testing %c   %d%%",m.running?'B':'A',bound(m.progress,0,100));
  begin(g,t,"Antenna test",busy?"Radio busy":running?tmp:m.gps?"GPS antenna":"Mesh antenna");
  for(int k=0;k<2;k++){
    int x=k?162:4;
    bool active=k==int(m.gps),sel=m.focus==k;
    C v=active?p.active:p.card,c=active?p.accent:fog;
    if(sel){v=p.accent;c=black;}
    panel(g,x,43,154,28,sel||active?p.accent:p.line,v,sel);
    if(active)g.fillRect(x+44,68,66,2,sel?black:p.accent);
    if(k)gpsGlyph(g,x+48,50,c,v);else icon(g,x+43,50,1,c);
    type(g,x+66,51,74,Head,k?"GPS":"Mesh",c,v);
  }
  world(g,t,73,105,24,0,0);
  for(int k=0;k<2;k++){
    const int x=k?212:4;
    const auto&s=m.side[k];
    const bool win=both&&m.winner==k,sel=m.focus==2+k;
    C cc=win?mint:k?blue:lilac;
    C v=row(g,p,x,74,104,103,sel);
    box(g,x+6,80,17,15,cc);
    type(g,x+6,83,17,Tag,k?"B":"A",black,cc,Centre);
    label(g,x+26,83,73,Tag,s.name,white,v);
    number(g,x+4,111,96,s.have?s.big:"-",cc,v,Centre);
    label(g,x+4,127,96,Tag,s.unit,white,v,Centre);
    g.drawFastHLine(x+9,140,86,p.line);
    label(g,x+5,146,94,Text,s.line1,white,v,Centre);
    label(g,x+5,160,94,Text,s.line2,fog,v,Centre);
    whip(g,k?185:130,110,m.ear[k],cc,f);
  }
  thumper(g,t,116,92,86);
  C c=one||busy?gold:both&&m.winner>=0?mint:both?gold:p.accent;
  C v=mix(p.bar,c,.09f);
  g.fillRect(0,178,320,40,v);g.drawFastHLine(0,178,320,c);
  if(one){
    alarm(g,11,191,gold);
    type(g,34,184,280,Head,"Turn it off before you change",gold,v);
    type(g,34,200,280,Head,"the antenna",gold,v);
    if(*m.result)label(g,143,201,167,Tag,m.result,white,v,Right);
  }else if(running){
    title(g,10,192,300,*m.result?m.result:tmp,white,v,Head,Centre);
    track(g,14,206,292,bound(m.progress,0,100),100,p.accent,p.line);
  }else if(both && m.winner>=0){
    cup(g,24,185);
    const char *split=strstr(m.result,": ");
    if(split && split>m.result){
      char s[48];int n=int(split-m.result);memcpy(s,m.result,n);s[n]=0;
      title(g,46,190,267,s,c,v);label(g,46,202,268,Tag,split+2,white,v);
    }else title(g,45,197,267,m.result,c,v);
  }else if(length(Head,m.result)>300)lines(g,10,198,300,m.result,c,v,Tag);
  else title(g,7,197,306,m.result,c,v,Value,Centre);
  const char* ctrl=busy?"":running?"":one?"":keypad?"Arrows + Center":"Tap a side";
  if(*m.hint && (!*ctrl || length(Text,m.hint)>175))foot(g,p,m.hint,"");
  else foot(g,p,*m.hint?m.hint:ctrl,*m.hint?ctrl:"");
}
namespace ink {
// Left-to-right carrot root. The blade tapers continuously to its true end.
// The fixed greens sit outside the measured width.
inline void root(GX&g,int x,int y,int w){
  constexpr C leaf=rgb565(0xa6ff6b),vein=rgb565(0x38d48a),stem=rgb565(0x128d76),
              top=rgb565(0xffda79),body=rgb565(0xff882d),side=rgb565(0xe04a24),notch=rgb565(0xba322b);
  if(w<1)return;
  for(int j=0;j<3;j++){
    int s=j-1,l=12-(j==1?0:2);
    for(int i=0;i<l;i++){
      int y0=y+s*(1+i*2/3);
      g.drawFastVLine(x-i,y0-1,3,i<5?stem:vein);
      if(i>=6 && i<l-1)g.drawFastVLine(x-i,y0-2,4,vein);
      if(i>6)g.drawPixel(x-i,y0-1,leaf);
    }
  }
  for(int i=0;i<w;i++){
    int u=x+i,h=lo(lo(4+i,7),1+((w-1-i)*7)/w);
    g.drawFastVLine(u,y-h,2*h,body);
    g.drawPixel(u,y-h,top);g.drawPixel(u,y+h-1,side);
    if(h>2)g.drawPixel(u,y+h-2,side);
    if(h>3 && i>1&&i<w/2)g.drawPixel(u,y-h+1,orange);
    if(h>3 && i%13==6)g.drawFastVLine(u,y-h+1,3,side);
    if(h>4 && i%17==12)g.drawFastVLine(u,y+h-4,3,notch);
    if(h>3 && i%13==7)g.drawFastVLine(u,y-h+1,2,top);
  }
}
// A 56 x 48 wooden produce crate, with three carrots and a metal nameplate.
inline void crate(GX&g,int x,int y,int f){
  constexpr C walnut=rgb565(0x5c2435),wood=rgb565(0xad4a34),edge=rgb565(0xf4914f),
              tip=rgb565(0xffdf79),leaf=rgb565(0xa7fc68),green=rgb565(0x47db5f),dark=rgb565(0x1d9368);
  auto r=[&](int i,int j,int w,int h,C c){g.fillRect(x+i,y+j,w,h,c);};
  r(2,23,52,14,black);
  for(int k=0;k<3;k++){
    int X=13+k*15,Y=k==1?11:16,D=k-1;
    for(int j=0;j<3;j++){
      int d=j-1;
      for(int i=0;i<9;i++){
        int u=X+d*i*3/4+D*i/3,v=Y-1-i*(d?3:4)/4;
        r(u-2,v-1,5,4,black);r(u-1,v,3,3,d==1?dark:green);r(u-1,v,2,1,leaf);
      }
    }
    for(int j=0;j<19;j++){
      int u=X-D*j/3,v=Y+j,w=lo(4+j,8-j/4);
      r(u-w-1,v,2*w+2,1,black);r(u-w,v,2*w,1,wood);r(u-w,v,2*w-2,1,orange);
      if(j>0 && j%5==0)r(u-w,v,4,1,wood);
      else r(u-w+1,v,2,1,tip);
      if(j==0)r(u-w,v,2*w,1,tip);
    }
  }
  r(0,25,56,11,black);r(2,36,52,11,black);
  for(int j=0;j<2;j++){
    int v=27+9*j;r(2,v,52,8,walnut);r(3,v,50,6,wood);r(3,v,50,1,edge);
    for(int i=0;i<3;i++)r(10+i*11,v+3+i%2,6,1,walnut);
  }
  for(int u:{4,45}){
    r(u,26,7,19,walnut);r(u+1,26,5,18,edge);r(u+2,27,3,17,wood);
    for(int v:{28,40}){r(u+2,v,2,2,black);r(u+2,v,2,1,tip);}
  }
  r(20,29,16,13,black);r(21,30,14,11,tip);r(22,31,12,9,wood);
  r(24,33,2,3,white);r(30,33,2,3,white);r(24,36,8,3,white);r(26,37,4,1,black);
  star(g,x+3,y+10,snow,1+f/3);star(g,x+53,y+6,gold,2-f/3);
}
inline void loop(GX&g,int x,int y,C c){
  for(int d:{-1,1}){
    g.fillRect(x-5,y+4*d-1,11,2,c);
    g.fillRect(x-6*d-1,y+(d>0?0:-3),2,4,c);
    point(g,x+d*4,y+4*d-3,d,c);
  }
}
inline void percent(char*b,int len,float v){
  if(!isfinite(v)||v<0||v>100){snprintf(b,len,"-");return;}
  int n=int(v*10.f+.5f);
  if(!n&&v>0)snprintf(b,len,"<0.1%%");
  else if(n%10)snprintf(b,len,"%d.%d%%",n/10,n%10);
  else snprintf(b,len,"%d%%",n/10);
}
inline const char* kind(HogKind k){
  static constexpr const char* a[]={"Repeater","Person","Unsure","You","Other"};return a[k];
}
} // ink
inline void hogs(GX&g,const Theme&t,const HogModel&m,uint32_t ms){
  using namespace ink;
  Ink p(t);const int f=phase(ms);
  char text[32];snprintf(text,sizeof text,"Last %d min",m.minutes);
  begin(g,t,"Carrot hogs",text);
  if(m.n==0)empty(g,t,"Nobody heard yet",m.says,"",f);
  else{
    scene(g,t,54,157,f);crate(g,240,44,f);
    for(int i=0;i<2;i++){
      int x=10+i*104;percent(text,sizeof text,i?m.you:m.busy);
      number(g,x,58,101,text,i?p.accent:gold,p.bg);
      type(g,x,73,97,Tag,i?"Your share":"Air busy",fog,p.bg);
    }
    g.drawFastVLine(102,48,32,p.line);
    // Wide speech caption takes the full bottom of the banner.
    if(*m.says){
      int w=lo(226,length(Text,m.says)+3);
      g.fillRect(10,84,w,11,p.bg);label(g,10,85,w,Text,m.says,white,p.bg);
    }
    float peak=.001f;
    for(int j=0;j<m.n;j++)if(isfinite(m.rows[j].pct)&&m.rows[j].pct>peak)peak=m.rows[j].pct;
    for(int i=0;i<HOG_ROWS && m.first+i<m.n;i++){
      int j=m.first+i,y=99+i*29;
      const auto&r=m.rows[j];bool sel=m.sel==j;
      C v=row(g,p,4,y,311,28,sel);
      if(r.circles)loop(g,20,y+14,coral);
      else if(r.kind==HOG_REPEATER)icon(g,11,y+6,RepeaterIcon,lilac);
      else if(r.kind==HOG_PERSON)rmui::glyphIcon(g,11,y+5,1,blue,v);
      else if(r.kind==HOG_YOU)tick(g,14,y+10,mint);
      else type(g,11,y+9,16,Head,r.kind==HOG_UNSURE?"?":"+",fog,v,Centre);
      label(g,33,y+4,101,Tag,r.name,sel?p.accent:white,v);
      label(g,33,y+16,102,Text,r.detail,r.circles?coral:fog,v);
      int w=isfinite(r.pct)&&r.pct>0?hi(1,int(103*(r.pct/peak)+.5f)):0;
      root(g,149,y+14,w);
      percent(text,sizeof text,r.pct);title(g,255,y+14,53,text,r.kind==HOG_YOU?mint:white,v,Head,Right);
    }
    rail(g,p,99,115,m.n,m.first,HOG_ROWS);
  }
  foot(g,p,m.n?(keypad?"Arrows pick   Center opens":"Tap a name for details"):"Back to Airtime","Only listens");
}
inline void hogStory(GX&g,const Theme&t,const HogStory&m,uint32_t ms){
  using namespace ink;
  Ink p(t);int f=phase(ms);
  begin(g,t,"Carrot hogs",kind(m.row.kind));
  world(g,t,42,116,0,179,0);
  thumper(g,t,217,45,113);crate(g,191,111,f);
  title(g,10,59,186,m.row.name,white,p.bg);
  char text[24];percent(text,sizeof text,m.row.pct);
  number(g,10,87,145,text,gold,p.bg);
  type(g,10,107,165,Tag,"Share of airtime",fog,p.bg);
  lines(g,10,135,175,m.says,white,p.bg,Tag);
  stat(g,p,5,162,"Packets",m.packets);stat(g,p,161,162,"Repeats",m.repeats);
  stat(g,p,5,189,"Circles",m.circles,m.row.circles?coral:white);stat(g,p,161,189,"Signal",m.signal);
  foot(g,p,"Back to Carrot hogs","Only listens");
}
} // meshui
#endif
