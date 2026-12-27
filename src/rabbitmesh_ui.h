// Shared 320 x 240 surfaces. This file has no input, storage or radio operations.
#pragma once
#include "rabbitmesh_face.h"
#if RM_HANDHELD
#include "deck_ui.h"
#endif
#if RM_HANDHELD && RM_TOOLS_UI
#define RM_SYSTEM_UI 1
// The firmware owns all rich text including emoji. Keep the native path for those strings.
int drawUtf8(lgfx::LovyanGFX&,const char*,int,int,int);
namespace rmui {
using namespace rmtools;
inline bool printable(const char*s){
  if(!s)return true;
  for(;*s;s++)if((unsigned char)*s<32 || (unsigned char)*s>126)return false;
  return true;
}
template<class G> inline void label(G&g,int x,int y,int w,int f,const char*s,C fg,C bg,Align align=Left){
  if(!s || !s[0] || w<3)return;
  if(printable(s)) {type(g,x,y,w,f,s,fg,bg,align);return;}
  g.setFont(&fonts::Font2);g.setTextColor(fg,bg);
  drawUtf8(g,s,x,y+(cap(f)-16)/2,w);
}
template<class G> inline void glyphIcon(G&g,int x,int y,int i,C c,C bg){
  if(i==2 || i==3){mark(g,x,y,i==2?Pin:Apps,c,bg);return;}
  if(i==0){
    box(g,x,y+1,16,11,c);box(g,x+2,y+3,12,7,bg);
    g.fillTriangle(x+3,y+10,x+3,y+15,x+8,y+10,c);
    for(int j=0;j<3;j++)g.fillRect(x+4+3*j,y+6,2,2,c);
  }else if(i==1){
    g.fillCircle(x+6,y+4,3,c);g.fillCircle(x+12,y+5,2,c);
    g.fillCircle(x+6,y+13,5,c);g.fillCircle(x+12,y+13,3,c);
    g.fillRect(x,y+14,16,5,bg);
  }else{
    for(int k=0;k<3;k++){
      g.fillRect(x,y+2+k*5,15,2,c);
      g.fillRect(x+(k==1?9:3),y+k*5,4,5,c);
    }
  }
}
inline C accent(int slot,const Ink&p){
  const C choices[]={p.accent,lilac,mint,gold,rose};
  return choices[slot%5];
}
template<class G> inline void header(G&g,const Theme&t,const char* title,const char* right){
  const Ink p(t);
  g.fillRect(0,18,320,23,p.bar);g.drawFastHLine(0,41,320,p.line);
  int start=8;
  if(!keypad){mark(g,6,22,Back,p.accent,p.bar);start=29;}
  int icon=-1;
  if(title){
    if(!strcmp(title,"Messages"))icon=0;
    else if(!strcmp(title,"Contacts"))icon=1;
    else if(!strcmp(title,"Deck") || !strcmp(title,"All tools"))icon=3;
    else if(!strcmp(title,"Quick settings") || !strcmp(title,"Settings") || !strcmp(title,"Display") || !strcmp(title,"Theme"))icon=4;
  }
  if(icon>=0){glyphIcon(g,start,22,icon,accent(icon,p),p.bar);start+=22;}
  if(title && icon<0){
    int glyph=-1;
    if(!strcmp(title,"Wardrive"))glyph=Mesh;
    else if(!strcmp(title,"Review"))glyph=Disk;
    else if(!strcmp(title,"Bluetooth device"))glyph=Tooth;
    else if(!strcmp(title,"WiFi network"))glyph=Wifi;
    else if(!strcmp(title,"WiFi + BT wardrive"))glyph=Wifi;
    else if(!strcmp(title,"Review a run") || !strcmp(title,"Found on the drive") ||
            !strcmp(title,"Found: wifi + bt"))glyph=Disk;
    if(glyph>=0){mark(g,start,22,glyph,p.accent,p.bar);start+=22;}
  }
  int rw=right && *right?lo(157,length(Tag,right)):0;
  int room=312-start-(rw?rw+6:0);
  const char *s=title?title:"";
  int f=length(Head,s)<=room?Head:Tag;
  label(g,start,f==Head?24:26,room,f,s,white,p.bar);
  if(rw)label(g,312-rw,26,rw,Tag,right,p.accent,p.bar,Right);
}
template<class G> inline void homeTop(G&g,const Theme&t,const char*clock,const char*date,
                                      unsigned contacts,bool ble,bool linked,uint32_t ms){
  const Ink p(t);
  const C night=mix(p.bg,p.card,.35f);
  rmface::skyline(g,t,18,43,76,230,night);
  compactMotion(g,rabbitScene(t.scene)?t.scene-SCENE_NEONRABBIT:0,ms/250,19,41,254,63);
  rmface::portrait(g,t,12,19,42,42,ms);
  char hour[6]={};int i=0;
  while(i<5 && clock[i] && ((clock[i]>='0' && clock[i]<='9') || clock[i]==':' || clock[i]=='-')){
    hour[i]=clock[i];++i;
  }
  // The compact numeric atlas has no colon. Place it on the same baseline.
  int f=Big;
  if(length(f,hour)+8+(clock[i]?length(Tag,clock+i)+5:0)>86)f=Value;
  int px=74,py=28+(21-cap(f))/2;
  for(int j=0;j<i;j++){
    if(hour[j]==':'){
      const int d=f==Big?4:3;
      for(int k=1;k<=2;k++)g.fillRect(px+2,py+cap(f)*k/3-d/2,d,d,white);
      px+=d+4;
    }else{
      const char ch[2]={hour[j],0};
      type(g,px,py,22,f,ch,white,night);px+=advance(f,ch[0]);
    }
  }
  if(clock[i] && px<159)type(g,px+1,39,164-px,Tag,clock+i,p.accent,night);
  type(g,166,25,88,Tag,date && *date?date:"No clock",white,night);
  char line[30]; snprintf(line,sizeof line,"%u contacts",contacts);
  type(g,166,42,86,Text,line,fog,night);
  const C c=linked?mint:ble?lilac:fog;
  box(g,258,31,56,17,night);
  type(g,259,35,54,Tag,linked?"Linked":ble?"BT on":"BT off",c,night,Centre);
  g.drawFastHLine(0,61,320,p.line);
}
template<class G> inline void avatar(G&g,const Theme&t,int x,int y,int r,const char*name,int kind){
  Ink p(t);char ini[3]={};
  const unsigned char* s=(const unsigned char*)(name?name:"");
  auto alpha=[](int k){return (k>='0' && k<='9')||(k>='A'&&k<='Z')||(k>='a'&&k<='z');};
  auto upper=[](int k){return k>='a' && k<='z'?k-32:k;};
  while(*s && !alpha(*s))s++;
  int hash=0;
  for(const unsigned char*k=s;*k;k++)hash=(hash*31+*k)%1009;
  if(kind==10)ini[0]='#';
  else if(!*s)ini[0]='?';
  else {
    ini[0]=(char)upper(*s);const char* space=strchr((const char*)s,' ');
    if(space && alpha(space[1]))ini[1]=(char)upper(space[1]);
    else if(alpha(s[1]))ini[1]=(char)upper(s[1]);
  }
  C c=kind==10?p.accent:accent(hash,p);
  C bg=mix(p.card,c,.15f);
  if(kind==2){g.fillCircle(x,y,r-1,bg);g.drawCircle(x,y,r-1,c);}
  else panel(g,x-r,y-r,r*2,r*2,mix(bg,c,.3f),bg);
  type(g,x-r+1,y-4,2*r-2,Tag,ini,c,bg,Centre);
}
template<class G> inline void count(G&g,const Ink&p,int x,int y,int n,C color){
  char buf[8];snprintf(buf,sizeof buf,"%u",(unsigned)(n>99?99:n));
  if(n>99)strcpy(buf,"99+");
  const int w=hi(16,length(Tag,buf)+8);
  box(g,x-w,y,w,14,color);type(g,x-w,y+3,w,Tag,buf,p.bg,color,Centre);
}
template<class G> inline void recent(G&g,const Theme&t,int y,int h,bool on,const char*name,
       int kind,const char*msg,const char*ago,int n,bool mention,const char* state=""){
  const Ink p(t);const C bg=on?p.active:p.card;
  panel(g,6,y+1,308,h-2,on?p.accent:p.line,bg,on);
  const int left=h>=40?48:42;
  avatar(g,t,h>=40?26:23,y+h/2,h>=40?14:11,name,kind);
  const int tw=lo(80,length(Text,ago));
  const int y1=y+(h>=40?7:5),y2=y+h-(h>=40?15:13);
  int f=h>=40?Head:Tag;
  label(g,left,y1,300-left-tw,f,name,n?p.accent:white,bg);
  type(g,306-tw,y1+1,tw,Text,ago,fog,bg,Right);
  int end=306;
  if(n){count(g,p,306,y2-3,n,!strcmp(state,"Muted")?fog:mention?gold:p.accent);end-=35;}
  else if(*state){type(g,250,y2,56,Tag,state,mention?gold:fog,bg,Right);end-=58;}
  label(g,left,y2,end-left,Text,msg,n?white:fog,bg);
}
template<class G> inline void emptyHome(G&g,const Theme&t){
  const Ink p(t);panel(g,6,66,308,99,p.line,p.card);
  glyphIcon(g,152,83,0,p.accent,p.card);
  type(g,8,108,304,Head,"No messages yet",white,p.card,Centre);
  type(g,8,132,304,Text,keypad?"Press M to open Chats":"Tap Chats to start",fog,p.card,Centre);
}
template<class G> inline void dock(G&g,const Theme&t,int selected,int unread){
  const Ink p(t);
  const char* const names[]={"Chats","People","Map","Deck","Settings"};
  for(int i=0;i<5;i++){
    const bool on=selected==i;const C bg=on?p.active:p.card;
    const C c=on?p.accent:accent(i,p);
    const int x=8+62*i;
    panel(g,x,178,56,56,on?p.accent:p.line,bg,on);
    glyphIcon(g,x+20,188,i,c,bg);
    type(g,x+2,214,52,Tag,names[i],on?c:white,bg,Centre);
    if(!i && unread)g.fillRect(x+45,184,5,5,gold);
  }
}
template<class G> inline void contact(G&g,const Theme&t,int y,int h,bool on,const char*name,int kind,
                                  const char* detail,const char*ago,bool fav){
  Ink p(t);C bg=on?p.active:p.card;
  panel(g,5,y+1,309,h-2,on?p.accent:p.line,bg,on);
  avatar(g,t,22,y+h/2,11,name,kind);
  int end=303-lo(85,length(Text,ago));
  label(g,42,y+5,end-48-(fav?12:0),Tag,name,on?p.accent:white,bg);
  if(fav)type(g,end-13,y+6,10,Tag,"*",gold,bg);
  type(g,end,y+5,304-end,Text,ago,fog,bg,Right);
  label(g,42,y+20,260,Text,detail,fog,bg);
}
template<class G> inline void toggle(G&g,const Ink&p,int x,int y,bool on){
  const C c=on?p.accent:fog;box(g,x,y,30,14,mix(p.card,c,on?.34f:.12f));
  box(g,x+(on?18:2),y+2,10,10,c);
}
enum Row { Action,ValueRow,Toggle,Submenu,Adjust,Info,Section };
template<class G> inline void menuRow(G&g,const Theme&t,int y,int h,Row kind,const char*name,const char*value,
                                      bool on,bool enabled=false,bool edit=false){
  const Ink p(t);
  if(name && kind==Info){
    if(!strcmp(name,"needs"))name="Needs";
    else if(!strcmp(name,"status"))name="Status";
  }
  if(name && kind==Section){
    if(!strcmp(name,"scan"))name="SCAN";
    else if(!strcmp(name,"survey"))name="SURVEY";
  }
  C bg=on?p.active:p.card;
  if(kind==Section){
    label(g,12,y+10,288,Tag,name,p.accent,p.bg);
    int x=lo(301,20+length(Tag,name));
    if(x<301)g.drawFastHLine(x,y+14,307-x,p.line);
    return;
  }
  // The touchscreen starts with wheel focus hidden. Give the primary row a distinct tint.
  const bool primary=kind==Action && name &&
    (!strcmp(name,"start / stop survey") || !strcmp(name,"start / stop"));
  if(primary && !on)bg=mix(p.card,p.accent,.07f);
  panel(g,5,y+1,309,h-2,on?p.accent:primary?mix(p.line,p.accent,.55f):p.line,bg,on);
  // Mark the existing actions in place. Retain original focus, order and hit rectangles.
  if(kind==Action && (!value || !*value) && name){
    int symbol=-1;
    const char* text=name;
    if(!strcmp(name,"start / stop survey")) { symbol=Drive; text="Start / stop survey"; }
    else if(!strcmp(name,"start / stop")) { symbol=Drive; text="Start / stop"; }
    else if(!strcmp(name,"live view + nodes")) { symbol=Mesh; text="Live view + nodes"; }
    else if(!strcmp(name,"live view")) { symbol=Signal; text="Live view"; }
    else if(!strcmp(name,"show coverage on map")) { symbol=Pin; text="Show coverage on map"; }
    else if(!strcmp(name,"review a run")) { symbol=Disk; text="Review a run"; }
    else if(!strcmp(name,"what was found (this log)")) { symbol=Disk; text="What was found (this log)"; }
    else if(!strcmp(name,"follow one (with the direction arrow)")) {symbol=Pin;text="Follow one (with the direction arrow)";}
    if(symbol>=0){
      mark(g,13,y+6,symbol,p.accent,bg);
      label(g,37,y+10,263,Tag,text,on||primary?p.accent:white,bg);
      return;
    }
  }
  int right=303;
  if(kind==Submenu){
    for(int j=0;j<5;j++){
      g.fillRect(299+j,y+9+j,2,2,p.accent);g.fillRect(299+j,y+17-j,2,2,p.accent);
    }
    right-=14;
  } else if(kind==Toggle){toggle(g,p,274,y+7,enabled);right-=40;}
  if(kind==Adjust)right-=20;
  int available=right-16;
  const int f=kind==Info?Text:Tag;
  // A long status goes in the smaller type.
  const int vf=kind==Info && value && length(Tag,value)>available-length(f,name)-12?Text:Tag;
  int vw=value && *value && kind!=Toggle?lo(length(vf,value),hi(available/2,available-length(f,name)-12)):0;
  // Keep both controls within the existing right-half tap targets.
  if(kind==Adjust)vw=lo(102,hi(20,vw));
  int vx=right-vw;
  if(kind==Adjust){
    const C c=on?p.accent:fog;
    for(int k=0;k<2;k++){
      int a=k?right+5:vx-20;
      box(g,a,y+6,15,16,mix(bg,c,.16f));
      g.fillRect(a+4,y+13,7,2,c);
      if(k)g.fillRect(a+7,y+10,2,8,c);
    }
    if(edit)box(g,vx-3,y+6,vw+6,16,p.accent);
  }
  if(vw)label(g,vx,y+10,vw,vf,value,edit?p.bg:kind==Info?white:on?p.accent:fog,edit?p.accent:bg,Right);
  label(g,15,y+10,vx-16-(vw?10:0)-(kind==Adjust?17:0),f,name,kind==Info?fog:on?p.accent:white,bg);
}
// Keep the 18 px native text grid, line breaks, and scrolling. Non-ASCII and
// wide strings retain the existing rich-text renderer and measured width.
template <class G> inline bool pageLine(G&g,const Theme&t,int y,int index,const char*src,bool details){
  const Ink p(t);
  const bool note=src && src[0]=='#';
  const char* words=note?src+1:src;
  if(!words || !*words)return true;
  const C bg=index%2?p.bar:p.card;
  const C fg=note?fog:index==0?p.accent:white;
  box(g,5,y,309,17,bg);
  g.setTextColor(fg,bg);
  if(!details || !printable(words))return false;
  // Keep the original words, delimiters and numbers, including wrapped continuation lines.
  const char* sep=strstr(words,"  ");
  if(!note && sep && sep>words && sep-words<14){
    char key[15]={};
    memcpy(key,words,sep-words);
    while(*sep==' ')sep++;
    if(length(Tag,key)<=79 && length(Text,sep)<=208){
      type(g,12,y+4,79,Tag,key,p.accent,bg);
      type(g,97,y+4,208,Text,sep,white,bg);
      return true;
    }
  }
  const int f=(!index || !strncmp(words,"press:",6))?Tag:Text;
  if(length(f,words)>296)return false;
  type(g,12,y+4,296,f,words,fg,bg);
  return true;
}
template<class G> inline void emptyPage(G&g,const Theme&t){
  const Ink p(t);
  panel(g,5,77,310,83,p.line,p.card);
  mark(g,152,96,Disk,p.accent,p.card);
  type(g,15,128,290,Tag,"Nothing here yet",white,p.card,Centre);
}
// A tile's live figure in the width it has: the full words if they fit, else a shorter form
// that keeps the number. Nothing on the grid ends in dots.
inline void tileCaption(const char* s,int w,char* out,size_t n){
  static const char* const words[][2]={
    {"find a signal","Find signal"},{"mesh coverage","Coverage"},{"wifi sensing","Wi-Fi sense"},
    {"trackers/cams","Trackers"},{"brick breaker","Breaker"},{"sos & range","SOS, range"},
    {"start a drive","New drive"},{"sweep band","Sweep"},{"mesh paused","Paused"},
    {"range test on","Range on"},{"emergency","Emergency"},{"wigle log","WiGLE log"},{"all tools","All tools"}
  };
  for(const auto& p:words)if(!strcmp(s,p[0])){s=p[1];break;}
  snprintf(out,n,"%s",s);
  if(length(Text,out)<=w)return;
  unsigned long a=0,b=0;
  if(sscanf(s,"%luw %lubt",&a,&b)==2 || sscanf(s,"%lu wifi %lubt",&a,&b)==2)snprintf(out,n,"%lu/%lu",a,b);
  else if(strstr(s,"FOLLOWING") && sscanf(s,"%lu",&a)==1)snprintf(out,n,"%lu follow?",a);
  else if(strstr(s," mapped") && sscanf(s,"%lu",&a)==1)snprintf(out,n,a>9999?"%luk cams":"%lu cams",a>9999?a/1000:a);
  else if(!strncmp(s,"best ",5) || !strncmp(s,"last ",5))snprintf(out,n,"%s",s+5);
  if(length(Text,out)<=w)return;
  // "12.3 mi 1:02:03", "29.7 GB free": the figure and its unit
  char* sp=strchr(out,' ');
  if(sp && (sp=strchr(sp+1,' ')))*sp=0;
}
template<class G> inline void toolsGrid(G&g,const Theme&t,const deckdraw::Tile*tiles,int n,int focus,float phase){
  const Ink p(t);
  int rows=(n+2)/3;
  if(!rows)return;
  int tw=101,th=(240-42-(rows+1)*4)/rows;
  for(int i=0;i<n;i++){
    const auto& item=tiles[i];
    const bool on=i==focus;
    int x=4+i%3*(tw+4),y=46+i/3*(th+4);
    const C c=on?p.accent:accent(i,p),bg=on?p.active:p.card;
    panel(g,x,y,tw,th,on?p.accent:p.line,bg,on);
    if(item.icon==deckdraw::IC_WIFI)mark(g,x+7,y+(th-15)/2,Wifi,c,bg);
    else deckdraw::icon(g,t,item.icon,x+5,y+(th-20)/2,c,mix(c,white,.24f),phase);
    // Reserve a fixed location for the hardware shortcut. Keep the whole second line for values.
    label(g,x+29,y+5,tw-43,Tag,item.icon==deckdraw::IC_SPECTRUM?"Spectrum":item.title,on?c:white,bg);
    char fit[24];
    tileCaption(item.stat,tw-32,fit,sizeof fit);
    label(g,x+29,y+th-13,tw-32,Text,fit,item.live?mint:fog,bg);
    const char key[2]={item.key,0};
    type(g,x+tw-12,y+5,9,Tag,key,c,bg);
    if(item.live)g.fillRect(x+5,y+3,3,3,mint);
  }
}
template<class G> inline void companionNav(G&g,const Theme&t){
  const Ink p(t);
  g.fillRect(0,214,320,26,p.bar);g.drawFastHLine(0,214,320,p.accent);
  if(keypad){
    auto shortcut=[&](int x,int w,const char* key,const char* txt){
      const int kw=length(Tag,key)+10;
      box(g,x,219,kw,16,p.active);
      type(g,x,223,kw,Tag,key,p.accent,p.active,Centre);
      type(g,x+kw+4,223,w-kw-4,Text,txt,white,p.bar);
    };
    shortcut(9,108,"Center","Stats");shortcut(127,81,"Up","Play");
    shortcut(232,80,"<>","Tabs");
  }else{
    mark(g,10,220,Back,p.accent,p.bar);
    const int edge[]={34,126,224,320},icons[]={Signal,Shield,TagMark};
    const char* names[]={"Stats","Badges","Quests"};
    for(int j=0;j<3;j++){
      int x=edge[j]+1,w=edge[j+1]-edge[j]-3;
      box(g,x,218,w,19,p.card);
      mark(g,x+8,220,icons[j],accent(j,p),p.card);
      type(g,x+29,223,w-32,Tag,names[j],white,p.card);
    }
  }
}
template<class G,class Model> inline void stats(G&g,const Theme&t,const Model&m,uint32_t now){
  Ink p(t);
  const char* tabs[]={"Stats","Badges","Quests"};
  for(int i=0;i<3;i++){
    bool active=m.tab==i;int x=5+105*i;
    box(g,x,44,100,18,active?p.accent:p.card);
    type(g,x,49,100,Tag,tabs[i],active?p.bg:fog,active?p.accent:p.card,Centre);
  }
  char buf[60];
  if(!m.tab){
    rmface::skyline(g,t,66,74,90,244,p.bar);
    rmface::portrait(g,t,14,67,64,73,now);
    snprintf(buf,sizeof buf,"Level %lu",(unsigned long)m.level);
    number(g,91,75,113,buf,white,p.bar);
    const char* const names[]={"Sleepy","Calm","Curious","Excited"};
    chip(g,201,74,65,names[m.mood%4],p.accent,p.bar);
    snprintf(buf,sizeof buf,"%lu / %lu XP",(unsigned long)m.xpInto,(unsigned long)m.xpNext);
    type(g,91,98,158,Tag,buf,fog,p.bar);
    rail(g,91,114,149,5,p.accent,p.line,m.xpInto,m.xpNext);
    snprintf(buf,sizeof buf,"%d / %d badges",m.badgeGot,m.badgeTotal);
    type(g,91,125,152,Text,buf,white,p.bar);
    for(int i=0;i<m.nHead && i<4;i++){
      int x=5+157*(i%2),y=145+46*(i/2);
      panel(g,x,y,153,42,p.line,p.card);
      const int icons[]={Wifi,Cam,TagMark,Drive};
      mark(g,x+8,y+13,icons[i],accent(i,p),p.card);
      number(g,x+30,y+14,116,m.head[i],white,p.card,Head);
    }
  }else{
    for(int j=0;j<m.nRows;j++){
      const auto& r=m.rows[j];
      int h=m.tab==1?25:44,y=68+j*(h+1);
      const C c=r.got?mint:fog;
      panel(g,6,y,308,h,r.got?mix(p.line,mint,.32f):p.line,p.card);
      g.drawRect(15,y+7,10,10,c);
      if(r.got){g.drawLine(17,y+12,19,y+14,c);g.drawLine(19,y+14,25,y+7,c);}
      label(g,34,y+8,m.tab==1?126:188,Tag,r.name,r.got?white:fog,p.card);
      if(m.tab==1)label(g,162,y+8,143,Text,r.sub,c,p.card,Right);
      else{
        type(g,224,y+8,80,Tag,r.right,p.accent,p.card,Right);
        rail(g,34,y+27,164,4,r.got?mint:p.accent,p.line,r.pct,100);
        type(g,204,y+25,100,Text,r.sub,fog,p.card,Right);
      }
    }
    if(m.tab==1)snprintf(buf,sizeof buf,"%d / %d earned",m.badgeGot,m.badgeTotal);
    else snprintf(buf,sizeof buf,"%s",m.foot);
    type(g,6,226,308,Text,buf,fog,p.bg,Centre);
  }
}
struct Bar {
  const char* name; const char* clock; const char* battery;
  uint16_t unread;
  bool eco,saver,hold,radio,ble,linked,wifi,connected,gps,fix;
};
// Keep the original battery and animated signal functions, reserving their measured width.
template<class G> inline void status(G&g,const Theme&t,const Bar&m,int rx,int& bx,int& ex){
  const Ink p(t);const C bg=t.panel;
  auto end=[&](const char*s,C c){
    int w=length(Tag,s);rx-=w;type(g,rx,5,w,Tag,s,c,bg);rx-=7;
  };
  auto icon=[&](int id,C c){rx-=15;mark(g,rx,1,id,c,bg);rx-=4;};
  if(m.eco)end("ECO",mint);
  if(m.saver)end("SAVE",gold);else if(m.hold)end("80%",mint);
  if(m.ble)icon(Tooth,m.linked?blue:t.dim);
  if(m.wifi)icon(Wifi,m.connected?mint:t.dim);
  if(m.gps && !m.saver)icon(Pin,m.fix?gold:t.dim);
  if(!m.radio)end("NO RF",coral);
  int x=6;bx=ex=0;
  if(m.clock && *m.clock){int w=lo(80,length(Tag,m.clock));type(g,x,5,w,Tag,m.clock,white,bg);x+=w+9;}
  int cap=rx-x-(m.unread?34:0);
  const char* title=m.name && *m.name?m.name:"RabbitMesh";
  if(cap>=28){
    int w=lo(130,cap);
    label(g,x,5,w,Tag,title,p.accent,bg);
    x+=lo(w,length(Tag,title))+7;
  }
  if(m.unread){
    bx=x;ex=x+hi(16,length(Tag,m.unread>99?"99+":m.unread>9?"99":"9")+8);
    count(g,p,ex,2,m.unread,gold);
  }
}
template<class G> inline void setting(G&g,const Theme&t,int i,int x,int y,int w,int h,
                                       const char* name,const char* detail,bool on){
  const Ink p(t);const C c=on?p.accent:accent(i,p),bg=on?p.active:p.card;
  panel(g,x,y,w,h,on?p.accent:p.line,bg,on);
  const int xx=x+12,yy=y+(h-15)/2;
  box(g,xx-6,yy-6,27,27,mix(bg,c,.11f));
  static constexpr int symbols[]={-2,Radio,-3,-2,Tooth,Wifi,Pin,Timer,-4,-5,-6,Alert,-1,Signal,Disk,-7,-5,-8};
  const int k=(i<0||i>=18)?Apps:symbols[i];
  if(k>=0)mark(g,xx,yy,k,c,bg);
  else if(k==-1 || k==-2 || k==-5)glyphIcon(g,xx,yy,k==-1?0:k==-2?1:4,c,bg);
  else if(k==-3){
    for(int d=4;d<=10;d+=6){g.fillRect(xx+d,yy,2,15,c);g.fillRect(xx,yy+d,15,2,c);}
  }
  else if(k==-4){g.drawRect(xx,yy+1,15,11,c);g.fillRect(xx+4,yy+13,7,1,c);}
  else if(k==-6){g.fillRect(xx,yy+5,4,5,c);g.fillTriangle(xx+2,yy+7,xx+8,yy+1,xx+8,yy+13,c);g.fillRect(xx+10,yy+5,2,5,c);g.fillRect(xx+14,yy+3,1,9,c);}
  else if(k==-7){g.drawRect(xx,yy+3,14,9,c);g.fillRect(xx+14,yy+5,2,5,c);g.fillRect(xx+2,yy+5,7,5,c);}
  else {g.drawCircle(xx+7,yy+7,7,c);g.fillRect(xx+6,yy+6,2,6,c);g.fillRect(xx+6,yy+3,2,2,c);}
  int f=fitting(Head,name,w-47);
  label(g,x+41,y+(*detail?10:20),w-47,f,name,on?p.accent:white,bg);
  if(*detail)label(g,x+41,y+30,w-47,Text,detail,fog,bg);
}
template<class G> inline void bubble(G&g,const Theme&t,int x,int y,int w,int h,
                                    C fill,bool selected,bool mention,bool sent){
  const Ink p(t);
  panel(g,x,y,w,h,selected?p.accent:mention?gold:sent?mix(fill,p.accent,.44f):p.line,fill,selected);
}
template<class G> inline void note(G&g,const Theme&t,int x,int y,int w,int h,bool danger){
  Ink p(t);C c=danger?gold:p.accent;
  panel(g,x,y,w,h,c,t.panel);
  g.fillRect(x+2,y+5,2,h-10,c);
}
} // namespace rmui
#else
#define RM_SYSTEM_UI 0
#endif
