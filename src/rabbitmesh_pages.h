// The last full screens in the shared interface: Discover nearby, the progress page and
// the SOS countdown. Drawing only. Each keeps the rows and columns its view counts on.
#pragma once
#include "rabbitmesh_ui.h"
#if RM_SYSTEM_UI
#include "deck_scopes.h"
namespace rmpage {
using namespace rmtools;

// ---- Discover nearby ------------------------------------------------------------------------
struct Answer { const char* name; float they, we; int x, y; uint32_t since; bool on; };
inline C signalInk(float snr){return snr>0?mint:snr>-7?gold:coral;}
// The scope: every answer is drawn, the picked one last. at < 0 parks the sweep.
template<class G> inline void discoverScope(G&g,const Theme&t,int cx,int cy,int R,float at){
  const Ink p(t);
  dish(g,p,cx,cy,R,p.accent);
  if(at>=0)sweep(g,p,cx,cy,R,at,p.accent);
  g.fillCircle(cx,cy,3,white);
}
template<class G> inline void discoverBlip(G&g,const Answer&a){
  const C c=signalInk(a.we);
  if(a.since<900)g.drawCircle(a.x,a.y,4+(int)a.since/75,mix(c,rgb565(0x05060f),a.since/900.f));
  if(a.on)g.drawCircle(a.x,a.y,6,white);
  g.fillCircle(a.x,a.y,3,c);
}
// Rows start 18 px under the header, 22 px apart: DiscoverView::touch counts on it.
constexpr int DISC_X=122,DISC_THEY=250,DISC_WE=286;
template<class G> inline void discoverHead(G&g,const Theme&t,int n){
  const Ink p(t);char s[20];
  snprintf(s,sizeof s,"%d HEARD",n);
  type(g,DISC_X+3,48,90,Tag,s,p.accent,p.bg);
  type(g,DISC_THEY-22,48,42,Text,"They",fog,p.bg,Right);
  type(g,DISC_WE-10,48,34,Text,"We",fog,p.bg,Right);
}
template<class G> inline void discoverRow(G&g,const Theme&t,int y,const Answer&a){
  const Ink p(t);char s[12];
  const C bg=a.on?p.active:p.card;
  panel(g,DISC_X,y+1,194,20,a.on?p.accent:mix(p.bg,p.line,.7f),bg,a.on);
  rmui::label(g,DISC_X+8,y+7,DISC_THEY-DISC_X-34,Tag,a.name,a.on?p.accent:white,bg);
  snprintf(s,sizeof s,"%+.0f",a.they);type(g,DISC_THEY-22,y+7,42,Tag,s,signalInk(a.they),bg,Right);
  snprintf(s,sizeof s,"%+.0f",a.we);type(g,DISC_WE-10,y+7,34,Tag,s,signalInk(a.we),bg,Right);
}
template<class G> inline void discoverFoot(G&g,const Theme&t){
  type(g,DISC_X,222,194,Text,"dB, how well each side hears",fog,t.bg,Centre);
}
template<class G> inline void discoverNone(G&g,const Theme&t,bool live){
  const Ink p(t);
  panel(g,DISC_X,76,194,96,live?p.accent:p.line,p.card);
  mark(g,DISC_X+90,86,Mesh,live?p.accent:gold,p.card);
  type(g,DISC_X+6,112,182,Head,live?"Listening":"No answers",white,p.card,Centre);
  type(g,DISC_X+6,132,182,Text,live?"Asking repeaters in":"No repeater in direct range",fog,p.card,Centre);
  type(g,DISC_X+6,147,182,live?Text:Tag,live?"direct range to answer":keypad?"Center to try again":"Tap to try again",
       live?fog:p.accent,p.card,Centre);
}

// ---- progress: updates, backups, contact saves ----------------------------------------------
template<class G> inline void progress(G&g,const Theme&t,const char*what,uint32_t done,uint32_t total){
  const Ink p(t);char s[40];
  done=done<total?done:total;
  const int pct=(int)(100ULL*done/total);
  g.fillRect(0,0,320,240,p.bg);
  rmface::skyline(g,t,16,86,89,231,mix(p.bg,p.card,.34f));
  rmface::portrait(g,t,126,14,68,88,1100);
  panel(g,14,110,292,96,p.accent,p.card);
  const Line title(what);
  rmui::label(g,26,121,206,length(Head,title)<=206?Head:Tag,title,white,p.card);
  snprintf(s,sizeof s,"%d%%",pct);
  type(g,234,121,60,Head,s,p.accent,p.card,Right);
  constexpr int cells=32;                                     // 32 cells, 8 px apart
  const int lit=(int)((uint64_t)cells*done/total);
  for(int i=0;i<cells;i++)
    g.fillRect(32+8*i,146,6,16,i<lit?mix(p.accent,white,.30f*i/cells):i==lit?mix(p.card,p.accent,.45f):p.line);
  snprintf(s,sizeof s,"%lu of %lu kB",(unsigned long)(done/1024),(unsigned long)((total+1023)/1024));
  type(g,26,180,130,Text,s,fog,p.card);
  type(g,156,180,138,Text,"Please wait",fog,p.card,Right);
  type(g,10,219,300,Tag,"Don't power off",gold,p.bg,Centre);
}

// ---- SOS countdown --------------------------------------------------------------------------
// Its own red: a theme may set t.red to orange, and an emergency must look the same in all of them.
constexpr uint16_t SOS_RED=0xC8A4;
// Over the shockwaves the view draws.
template<class G> inline void sos(G&g,unsigned long left,const char*channel){
  const C red=SOS_RED;
  char s[72];
  banner(g,160-bannerWidth("SOS",6)/2,50,6,"SOS",white,red);
  snprintf(s,sizeof s,"SENDING IN %lu",left);
  banner(g,160-bannerWidth(s,3)/2,100,3,s,white,red);
  if(channel && *channel){
    snprintf(s,sizeof s,"To %s, with your position",channel);
    rmui::label(g,10,143,300,length(Head,s)<=300?Head:Tag,s,white,red,Centre);
  }
  box(g,60,176,200,26,white);
  type(g,64,185,192,Tag,keypad?"Any key cancels":"Tap anywhere to cancel",red,white,Centre);
}
} // namespace rmpage
#endif
