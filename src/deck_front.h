// Include only in deck.cpp or the preview. No dependency on the companion skin.
#pragma once
#include "deck_ui.h"
#if RM_TOOLS_UI
#include "deck_art.h"

namespace rmtools {
struct Front {
  uint32_t level=0, into=0, cost=50, tick=0;
  const char* name="THUMPER";
  bool urgent=false;   // an urgent MECP message waits, or SOS is on: both live behind ALL
  bool driving=false, lastTrip=false, listening=false, surveying=false, wifiOn=false, radioOn=false;
  char distance[20]={}, elapsed[18]={};
  uint32_t watch=0, flags=0, wifi=0, bt=0, stops=0, answered=0;
  float frequency=0, load=0;
};
enum Target { Miss=-1, Return=6, Warren=7, Library=8 };
inline int hit(int x,int y) {
  if(keypad)return Miss; // This board never uses virtual touch coordinates.
  if(x<0 || x>=320 || y<18 || y>=240)return Miss;
  if(y<90)return x<37?Return:x>=280?Library:Warren;
  if(x<5 || y<95)return Miss;
  int col=(x-5)/105,row=(y-95)/73;
  if(col>=3 || row>=2 || (x-5)%105>=100 || (y-95)%73>=67)return Miss;
  return row*3+col;
}
inline int moved(int at,int dx,int dy){
  if(at>=6){
    if(dy>0)return at==Return?0:at==Library?2:1;
    return bound(at+dx,Return,Library);
  }
  if(at<3 && dy<0)return Return+at;
  return bound(at/3+dy,0,1)*3+bound(at%3+dx,0,2);
}
// The M9 has a separate Back key. Up from a top card selects the rabbit.
// Down from the lower row selects All. Retrace the move to recover the column.
inline int movePad(int at,int dx,int dy,int& col){
  if(at==Warren || at==Library){
    if(at==Warren && dy>0)return col;
    if(at==Library && dy<0)return col+3;
    if(dx)return dx<0?Warren:Library;
    return at;
  }
  col=bound(at%3+dx,0,2);
  const int row=at/3+dy;
  return row<0?Warren:row>1?Library:row*3+col;
}
inline int runLen(const uint8_t*& data,int& i){
  int b=*data++;
  i=b&31;
  return b>=224?8+*data++:(b>>5)+1;
}
template<class G> inline void banner(G&g,const Ink&p,int id,const Front&m,int selected){
  using namespace bannerart;
  const uint8_t* skyData=city+offsets[id];
  const C* palette=sky+32*id;
  C night=mix(p.bg,p.card,.48f);
  // Taper the scenery into a dark type area. Both the crop and each RLE run are row bounded.
  for(int y=0;y<36;y++){
    for(int x=0;x<160;){
      int i,n=runLen(skyData,i);
      while(n>0){
        // The last columns of most skylines are padding: fade out before them.
        const bool pad=id && x>=138;
        const int f=pad?bound(150-x,0,12):x<47?bound(47-x,0,12):bound(x-100,0,12);
        int a=pad?(f?1:n):f==12?lo(n,x<47?36-x:id?138-x:n):f==0?lo(n,101-x):1;
        C c=f==12?palette[i]:f==0?night:mix(night,palette[i],f/12.f);
        g.fillRect(x*2,18+y*2,a*2,2,c);
        n-=a;x+=a;
      }
    }
  }
  compactMotion(g,id,m.tick,20,67,216,63);
  const uint8_t* faceData=face;
  const int bx=keypad?20:35,by=20+int(m.tick/10%2);
  const C* coat=outfit+24*id;
  for(int y=0;y<70;y++){
    for(int x=0;x<58;){
      int i,n=runLen(faceData,i);
      if(i && y+by<90)g.drawFastHLine(x+bx,y+by,n,coat[i]);
      x+=n;
    }
  }
  const int eyes=by+40;
  g.fillRect(bx+14,eyes-2,28,6,rgb565(0x0c1021));
  bool blink=m.tick%49==45;
  if(blink){
    for(int i=0;i<2;i++)g.fillRect(bx+16+i*14,eyes+1,10,1,coat[14]);
  } else {
    g.fillRect(bx+15,eyes,26,2,coat[14]);
    int shine=(m.tick*2u)%46;
    if(shine<=23)g.fillRect(bx+15+shine,eyes,3,2,white);
  }
  // The banner's centre is a button to the RabbitMesh companion. Both XP values are read from the tracker.
  char lv[24],xp[40];
  snprintf(lv,sizeof lv,"LV %lu",(unsigned long)m.level);
  snprintf(xp,sizeof xp,"%lu / %lu XP",(unsigned long)m.into,(unsigned long)m.cost);
  int lf=fitting(Value,m.name,108);
  type(g,97,28,108,lf,m.name,selected==Warren?p.accent:white,night);
  chip(g,97,47,lo(48,10+length(Tag,lv)),lv,p.accent,night);
  type(g,97,70,108,Tag,xp,fog,night);
  int at=97+lo(48,10+length(Tag,lv))+5;
  rail(g,at,53,205-at,5,p.accent,mix(p.card,fog,.26f),m.into,m.cost);
  g.drawFastHLine(0,89,320,p.line);
  if(keypad){
    if(selected==Warren){
      g.fillRect(0,18,320,2,p.accent);
      g.fillRect(0,88,320,2,p.accent);
      g.fillRect(0,20,2,68,p.accent);
      g.fillRect(318,20,2,68,p.accent);
    }
    return;
  }
  const C dark=rgb565(0x0d0c20);
  for(int j=0;j<2;j++){
    const int x=j?282:4,w=j?34:29;
    const bool focused=selected==(j?Library:Return);
    const bool hot=j && m.urgent;
    panel(g,x,34,w,40,focused?p.accent:hot?coral:mix(p.line,fog,.24f),dark,focused);
    mark(g,x+(w-15)/2,j?40:47,hot?Alert:j?Apps:Back,hot?coral:j?p.accent:white,dark);
    if(j)type(g,x+1,59,w-2,Tag,"ALL",hot?coral:white,dark,Centre);
  }
  if(selected==Warren)g.fillRect(38,88,241,2,p.accent);
}
inline unsigned long pct(uint32_t answers,uint32_t stops){
  return stops?(unsigned long)((uint64_t(answers)*100+stops/2)/stops):0;
}
template<class G> inline void tile(G&g,const Ink&p,int i,bool focus,int ic,const char* name,C key,
                                   const char* value,const char* detail,C small,bool on=false,bool warn=false){
  int x=5+(i%3)*105,y=(keypad?94:95)+(i/3)*(keypad?63:73);
  const C bg=focus?p.active:warn?mix(p.card,coral,.06f):p.card;
  panel(g,x,y,100,keypad?59:67,focus?p.accent:warn?mix(p.line,coral,.42f):p.line,bg,focus);
  if(focus)g.fillRect(x+2,y+9,2,keypad?41:49,p.accent);
  if(keypad)y-=2;
  mark(g,x+8,y+6,ic,key,bg);
  type(g,x+28,y+10,68,Tag,name,focus?p.accent:white,bg);
  if(on)g.fillRect(x+22,y+2,56,2,mint);
  if(keypad)y-=2;
  number(g,x+9,y+27,warn?61:83,value,white,bg);
  if(warn)mark(g,x+73,y+26,Alert,coral,bg);
  type(g,x+9,y+(keypad?48:50),83,Text,detail,small,bg);
}
template<class G> inline void padHints(G&g,const Ink&p,int selected,bool urgent){
  g.fillRect(0,219,320,21,p.bar);
  auto hint=[&](int x,int w,const char* key,const char* caption,bool active,bool warn=false){
    const int kw=length(Tag,key)+9;
    C color=warn?coral:active?p.accent:p.bar;
    if(active||warn)box(g,x-3,220,w,19,color);
    C keybg=active||warn?p.bg:mix(p.bar,p.accent,0.16f);
    box(g,x,222,kw,15,keybg);
    type(g,x,225,kw,Tag,key,p.accent,keybg,Centre);
    type(g,x+kw+5,225,w-kw-10,Tag,caption,active||warn?p.bg:white,color);
  };
  hint(7,102,"CENTER","Open",false);
  hint(111,108,"H","RabbitMesh",selected==Warren);
  hint(228,89,"L",urgent?"Urgent":"All tools",selected==Library,urgent);   // an urgent message or SOS
}
template<class G> inline void front(G&g,const Theme&t,const Front&m,int selected){
  const Ink p(t);
  g.fillRect(0,18,320,222,p.bg);
  banner(g,p,rabbitScene(t.scene)?t.scene-SCENE_NEONRABBIT:0,m,selected);
  char a[40],b[48];
  if(m.driving)snprintf(b,sizeof b,"Live  %s",m.elapsed);
  tile(g,p,0,selected==0,Drive,"DRIVE",turquoise,
    (m.driving||m.lastTrip)?m.distance:"Start",m.driving?b:m.lastTrip?"Last drive":"New drive",m.driving?mint:fog,m.driving);
  snprintf(a,sizeof a,"%lu",(unsigned long)m.watch);
  if(m.flags)snprintf(b,sizeof b,"%lu alert%s",(unsigned long)m.flags,m.flags==1?"":"s");
  else snprintf(b,sizeof b,"%s",m.listening?"Listening":"This session");
  tile(g,p,1,selected==1,Watch,"WATCH",gold,a,b,m.flags?coral:fog,m.listening,m.flags>0);
  snprintf(a,sizeof a,"%lu",(unsigned long)m.wifi);
  snprintf(b,sizeof b,"%lu Bluetooth",(unsigned long)m.bt);
  tile(g,p,2,selected==2,Wifi,"WIFI + BT",blue,m.wifiOn?a:"Idle",m.wifiOn?b:"View logs",fog,m.wifiOn);
  snprintf(a,sizeof a,"%lu%%",pct(m.answered,m.stops));
  snprintf(b,sizeof b,"%lu / %lu stops",(unsigned long)m.answered,(unsigned long)m.stops);
  tile(g,p,3,selected==3,Mesh,"MESH",lilac,m.stops?a:"--",m.stops?b:"Coverage",fog,m.surveying);
  snprintf(a,sizeof a,"%.3f",m.frequency);
  snprintf(b,sizeof b,"MHz  %.0f%% load",m.load);
  if(length(Text,b)>83)snprintf(b,sizeof b,"%.0f%% load",m.load);
  tile(g,p,4,selected==4,Radio,"RADIO",mint,m.radioOn?a:"Offline",m.radioOn?b:"RF monitor",fog);
  tile(g,p,5,selected==5,Fox,"FOX HUNT",rose,"Ready","Signal meter",fog);
  if(keypad)padHints(g,p,selected,m.urgent);
}
}  // namespace rmtools
#endif
