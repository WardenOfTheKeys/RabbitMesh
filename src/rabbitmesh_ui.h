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
    if(!strcmp(title,"Quick reply"))right="Sends immediately";
    if(!strcmp(title,"Messages") || !strcmp(title,"Quick reply") || !strcmp(title,"Message") ||
       !strcmp(title,"New message") || !strcmp(title,"Outbox") || !strcmp(title,"Messaging") ||
       !strcmp(title,"Waiting message"))icon=0;
    else if(!strcmp(title,"Contacts"))icon=1;
    else if(!strcmp(title,"Deck") || !strcmp(title,"All tools"))icon=3;
    else if(!strcmp(title,"Quick settings") || !strcmp(title,"Settings") || !strcmp(title,"Display") || !strcmp(title,"Theme"))icon=4;
  }
  if(icon>=0){glyphIcon(g,start,22,icon,accent(icon,p),p.bar);start+=22;}
  if(title && icon<0){
    int glyph=-1;
    if(!strcmp(title,"Wardrive") || !strcmp(title,"Channels") || !strcmp(title,"Discover nearby"))glyph=Mesh;
    else if(!strcmp(title,"Notifications") || !strcmp(title,"Alerts"))glyph=Alert;
    else if(!strcmp(title,"Map") || !strcmp(title,"GPS"))glyph=Pin;
    else if(!strcmp(title,"Bluetooth"))glyph=Tooth;
    else if(!strcmp(title,"Wi-Fi") || !strcmp(title,"Wi-Fi networks"))glyph=Wifi;
    else if(!strcmp(title,"Radio & Mesh"))glyph=Radio;
    else if(!strcmp(title,"Privacy"))glyph=Shield;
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
  if(rw)label(g,312-rw,26,rw,Tag,right,title && !strcmp(title,"Quick reply")?gold:p.accent,p.bar,Right);
  g.drawFastHLine(0,41,lo(98,start+length(f,s)+6),p.accent);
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
// Shared visual language for the inbox, Home, contact rows and message banners.
// Identity colours are deterministic. No dot on a contact implies presence.
enum Identity { ComposeRow=250, QueueRow=251 };
inline C identity(const Ink&p,const char* name,int kind){
  if(kind==10 || kind==ComposeRow)return p.accent;
  if(kind==QueueRow)return gold;
  uint32_t v=11;
  for(const unsigned char* s=(const unsigned char*)(name?name:"");*s;++s)v=(v*31+*s)%1009;
  const C accents[]={lilac,mint,blue,rose,gold,p.accent};
  return accents[v%6];
}
template<class G> inline void star(G&g,int x,int y,C c){
  const int row[]={16,16,56,511,254,124,124,238,198};
  for(int i=0;i<9;i++)for(int j=0;j<9;j++)if(row[i]&(256>>j))g.drawPixel(x+j,y+i,c);
}
template<class G> inline void plane(G&g,int x,int y,C c,C back){
  g.fillTriangle(x,y,x+14,y+6,x,y+12,c);
  g.fillTriangle(x,y+4,x+9,y+6,x,y+8,back);
}
template<class G> inline void avatar(G&g,const Theme&t,int x,int y,int r,const char*name,int kind){
  const Ink p(t);
  const C c=identity(p,name,kind),bg=mix(p.card,c,.18f);
  const C rim=mix(bg,c,.53f);
  if(kind==10 || kind==ComposeRow || kind==QueueRow){
    panel(g,x-r,y-r,2*r,2*r,rim,bg);
    if(kind==10){
      for(int j=-3;j<=3;j+=6){
        g.drawLine(x+j+1,y-6,x+j-1,y+6,c);
        g.drawLine(x+j+2,y-6,x+j,y+6,c);
        g.fillRect(x-6,y+j-1,13,2,c);
      }
    }else if(kind==QueueRow){
      plane(g,x-7,y-6,c,bg);
      g.drawFastHLine(x-7,y+8,12,c);
    }else{
      g.fillRect(x-7,y-1,15,3,c);g.fillRect(x-1,y-7,3,15,c);
    }
    return;
  }
  g.fillCircle(x,y,r-1,rim);g.fillCircle(x,y,r-2,bg);
  if(kind==2){
    // Relay mast
    g.drawLine(x-4,y+6,x,y-3,c);g.drawLine(x,y-3,x+4,y+6,c);
    g.drawFastHLine(x-3,y+3,7,c);g.fillCircle(x,y-3,2,c);
    for(int j=-1;j<=1;j+=2) {
      g.drawFastVLine(x+6*j,y-4,4,c);g.drawPixel(x+5*j,y-5,c);g.drawPixel(x+5*j,y,c);
    }
    return;
  }
  const unsigned char* s=(const unsigned char*)(name?name:"");
  auto alpha=[](int k){return (k>='0' && k<='9')||(k>='A'&&k<='Z')||(k>='a'&&k<='z');};
  auto upper=[](int k){return k>='a' && k<='z'?k-32:k;};
  while(*s && !alpha(*s))++s;
  if(!*s){glyphIcon(g,x-8,y-7,0,c,bg);return;}
  char ini[3]={(char)upper(*s),0,0};
  const char* space=strchr((const char*)s,' ');
  if(space && alpha(space[1]))ini[1]=(char)upper(space[1]);
  else if(alpha(s[1]))ini[1]=(char)upper(s[1]);
  if(length(Tag,ini)>2*r-4)ini[1]=0;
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
  const Ink p(t);const bool full=h>=40;
  const C c=identity(p,name,kind);
  const C bg=on?p.active:kind==ComposeRow?mix(p.bg,p.accent,.07f):p.card;
  const bool muted=!strcmp(state,"Muted"),silent=!strcmp(state,"Silent");
  panel(g,5,y+1,308,h-2,on?p.accent:mix(p.bg,p.line,.79f),bg,on);
  if(n || on)g.fillRect(6,y+9,2,h-18,mention?gold:on?p.accent:c);
  const int left=full?51:41;
  avatar(g,t,full?28:23,y+h/2,full?15:12,name,kind);
  const int tw=lo(66,length(Text,ago)),y1=y+(full?7:5),y2=y+h-(full?15:13);
  int edge=304-tw;
  if(tw)type(g,edge,y1+(full?1:0),tw,Text,ago,fog,bg,Right);
  if(kind==ComposeRow || kind==QueueRow){
    for(int j=0;j<2;j++){
      g.drawLine(296+j,y+h/2-4,300+j,y+h/2,c);
      g.drawLine(300+j,y+h/2,296+j,y+h/2+4,c);
    }
  }
  int end=305;
  if(n){
    count(g,p,end,y2-3,n,muted?fog:mention?gold:p.accent);
    end-=n>99?37:n>9?26:21;
  }
  if(mention){
    type(g,end-13,y2,13,Tag,"@",gold,bg,Centre);
    end-=17;
  }
  if(muted || silent){
    const int w=length(Text,state);
    type(g,end-w,y2,w,Text,state,fog,bg);
    end-=w+6;
  }
  if(kind==ComposeRow || kind==QueueRow)end-=16;
  label(g,left,y1,edge-left-7,full?Head:Tag,name,kind>=ComposeRow?c:on?p.accent:white,bg);
  char one[100];size_t i=0;
  for(;msg && msg[i] && i+1<sizeof one;i++)one[i]=msg[i]=='\n'||msg[i]=='\r'?' ':msg[i];
  one[i]=0;
  label(g,left,y2,end-left,Text,one,n&&!muted?white:fog,bg);
}
template<class G> inline void foot(G&g,const Theme&t,const char*left,const char*right){
  const Ink p(t);
  g.fillRect(0,218,320,22,p.bar);g.drawFastHLine(0,218,320,p.line);
  int w=lo(145,length(Tag,right));
  type(g,9,225,292-w,Text,left,fog,p.bar);
  type(g,312-w,225,w,Tag,right,p.accent,p.bar,Right);
}
template<class G> inline void inboxTop(G&g,const Theme&t,int total,int unread,const char*filter){
  const Ink p(t);
  const bool search=filter && filter[0];
  const int x=keypad?8:30;
  g.fillRect(0,18,320,23,p.bar);
  if(!keypad)mark(g,6,22,Back,p.accent,p.bar);
  if(search){
    g.drawCircle(x+6,28,5,p.accent);g.drawLine(x+10,32,x+15,37,p.accent);
  }else rmface::portrait(g,t,x-1,18,23,23,1800);
  char summary[28];
  if(search)snprintf(summary,sizeof summary,"%d match%s",total,total==1?"":"es");
  else if(unread)snprintf(summary,sizeof summary,"%d unread",unread);
  else snprintf(summary,sizeof summary,"%d chat%s",total,total==1?"":"s");
  int w=lo(121,length(Tag,summary)+16);
  const C c=unread && !search?p.accent:fog,plate=mix(p.bar,c,.15f);
  box(g,312-w,21,w,17,plate);type(g,312-w,25,w,Tag,summary,c,plate,Centre);
  label(g,x+28,24,276-x-w,Head,search?filter:"Messages",white,p.bar);
  g.drawFastHLine(0,41,320,p.line);
}
template<class G> inline void noResults(G&g,const Theme&t,int y,const char*title,const char*hint){
  const Ink p(t);
  const C night=mix(p.bg,p.card,.34f);
  rmface::skyline(g,t,y,61,89,211,night);
  rmface::portrait(g,t,137,y+2,46,59,1100);
  type(g,5,y+71,310,Head,title,white,p.bg,Centre);
  type(g,5,y+92,310,Text,hint,fog,p.bg,Centre);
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
    if(on)g.drawFastHLine(x+17,231,22,p.accent);
    if(!i && unread){g.fillCircle(x+45,187,5,bg);g.fillCircle(x+45,187,3,gold);}
  }
}
template<class G> inline void filters(G&g,const Theme&t,int y,const char*show,const char*sort,int focus){
  const Ink p(t);
  for(int k=0;k<2;k++){
    const bool active=focus==k;
    const int x=6+156*k;
    const C fg=active?p.accent:fog,bg=active?p.active:p.card;
    panel(g,x,y,151,22,active?p.accent:p.line,bg,active);
    type(g,x+9,y+7,34,Text,k?"Sort":"Show",fg,bg);
    type(g,x+48,y+7,85,Tag,k?sort:show,white,bg);
    for(int i=0;i<4;i++){
      g.fillRect(x+134+i,y+9+i,2,2,fg);g.fillRect(x+140-i,y+9+i,2,2,fg);
    }
  }
}
template<class G> inline void contact(G&g,const Theme&t,int y,int h,bool on,const char*name,int kind,
                                  const char* detail,const char*ago,bool fav){
  Ink p(t);C bg=on?p.active:p.card;
  panel(g,5,y+1,309,h-2,on?p.accent:p.line,bg,on);
  avatar(g,t,22,y+h/2,11,name,kind);
  int end=303-lo(85,length(Text,ago));
  label(g,42,y+5,end-48-(fav?12:0),Tag,name,on?p.accent:white,bg);
  if(fav)star(g,end-14,y+5,gold);
  type(g,end,y+5,304-end,Text,ago,fog,bg,Right);
  label(g,42,y+20,260,Text,detail,fog,bg);
}
template<class G> inline void connection(G&g,const Theme&t,int y,int h,bool focus,const char*title,const char*detail){
  const Ink p(t);const C bg=focus?p.active:p.card;
  panel(g,5,y+1,309,h-2,focus?p.accent:p.line,bg,focus);
  mark(g,14,y+(h-15)/2,Wifi,focus?p.accent:blue,bg);
  int width=lo(135,length(Text,detail));
  label(g,38,y+(h-8)/2,254-width,Tag,title,focus?p.accent:white,bg);
  type(g,303-width,y+(h-8)/2,width,Text,detail,fog,bg,Right);
}
template<class G> inline void postmark(G&g,const Theme&t){
  // New-message menu has exactly three rows. Keep the art below the targets.
  const Ink p(t);
  rmface::skyline(g,t,136,104,94,226,mix(p.bar,p.card,.32f));
  rmface::portrait(g,t,120,138,80,102,1700);
  const C c=mix(p.accent,p.bg,.45f);
  for(int k=0;k<3;k++){
    int x=198+k*5, y=194-k*4;
    g.drawLine(x,y,x+4+k,198,c);g.drawLine(x+4+k,198,x,202+k*4,c);
  }
}
template<class G> inline void toggle(G&g,const Ink&p,int x,int y,bool on){
  const C c=on?p.accent:fog;box(g,x,y,30,14,mix(p.card,c,on?.34f:.12f));
  box(g,x+(on?18:2),y+2,10,10,c);
}
// 28 px targets. A readout between the buttons is display only.
constexpr int decX=162, incX=286, stepWidth=28;
inline int stepAt(int x){
  return x>=decX&&x<decX+stepWidth?-1:x>=incX&&x<incX+stepWidth?1:0;
}
template<class G> inline void indicator(G&g,int x,int y,C hue){
  for(int k=0;k<5;k++){
    g.fillRect(x+k,y+k,2,2,hue);
    g.fillRect(x+k,y+8-k,2,2,hue);
  }
}
// Distinct palette cues for the built-in themes. Unknown names use the normal value row.
template<class G> inline bool paletteRow(G&g,const Ink&p,int y,const char*name,const char*value,C bg,bool on){
  static const char* const names[]={"Neon Rabbit","Red Team","Blue Team","Halloween","Thanksgiving",
    "Christmas","New Year's","Easter","4th of July"};
  static constexpr C hues[9][3]={
    {turquoise,lilac,rose},{coral,rose,gold},{blue,turquoise,mint},{rgb565(0xff9230),lilac,mint},
    {gold,rgb565(0xf57a22),coral},{mint,coral,white},{gold,rose,lilac},{mint,rose,lilac},{coral,white,blue}};
  int id=0;while(id<9&&strcmp(name,names[id]))id++;
  if(id==9)return false;
  for(int j=0;j<3;j++){
    C c=hues[id][j];
    box(g,15+j*10,y+7,10,14,c);
    g.drawFastHLine(18+j*10,y+8,4,mix(c,white,.65f));
  }
  label(g,53,y+10,142,Tag,name,on?p.accent:white,bg);
  if(value&&*value){
    const bool inUse=!strcmp(value,"active")||!strcmp(value,"showing now");
    const char* text=!strcmp(value,"showing now")?"SHOWING":!strcmp(value,"yours")?"DEFAULT":inUse?"ACTIVE":value;
    C c=inUse?mint:fog;C plate=mix(bg,c,.14f);
    box(g,214,y+5,92,18,plate);
    if(inUse){
      for(int i=0;i<2;i++){g.drawLine(220,y+13+i,223,y+16+i,c);g.drawLine(223,y+16+i,229,y+10+i,c);}
    }
    type(g,231,y+10,70,Tag,text,c,plate,Centre);
  }else if(on)indicator(g,296,y+9,p.accent);
  return true;
}

enum Row { Action,ValueRow,Toggle,Submenu,Adjust,Info,Section };
template<class G> inline void menuRow(G&g,const Theme&t,int y,int h,Row kind,const char*name,const char*value,
                                      bool on,bool enabled=false,bool edit=false,const char*context=""){
  const Ink p(t);
  if(name && kind==Info){
    if(!strcmp(name,"needs"))name="Needs";
    else if(!strcmp(name,"status"))name="Status";
    if(!strcmp(context,"Outbox")){
      if(!strcmp(name,"direct")){name="Direct";value="When the contact or a relay is heard";}
      else if(!strcmp(name,"channel")){name="Channel";value="When a relay is heard";}
      else if(!strcmp(name,"gives up")){name="Expires";value="After 12 hours or 5 rounds";}
      else if(!strcmp(name,"nothing waiting")){name="All sent";value="Outbox empty";}
    }
  }
  if(name && kind==Section){
    if(!strcmp(name,"scan"))name="SCAN";
    else if(!strcmp(name,"how it works"))name="HOW IT WORKS";
    else if(!strcmp(name,"survey"))name="SURVEY";
  }
  C bg=on?p.active:p.card;
  if(kind==Info)bg=p.bar;
  if(kind==Section){
    label(g,12,y+10,288,Tag,name,p.accent,p.bg);
    int x=lo(301,20+length(Tag,name));
    if(x<301)g.drawFastHLine(x,y+14,307-x,p.line);
    return;
  }
  // The touchscreen starts with wheel focus hidden. Give the primary row a distinct tint.
  const bool primary=(kind==Action || kind==ValueRow) && name &&
    (!strcmp(name,"start / stop survey") || !strcmp(name,"start / stop"));
  if(primary && !on)bg=mix(p.card,p.accent,.07f);
  panel(g,5,y+1,309,h-2,on?p.accent:primary?mix(p.line,p.accent,.55f):p.line,bg,on);
  if(on)g.fillRect(7,y+6,3,h-12,p.accent);
  if(kind==ValueRow && name && !strcmp(context,"Theme") && paletteRow(g,p,y,name,value,bg,on))return;
  if(primary && kind==ValueRow && value && (!strcmp(value,"start")||!strcmp(value,"stop"))){
    const bool stop=!strcmp(value,"stop");
    const bool mesh=!strcmp(context,"Wardrive");
    const C hue=stop?coral:p.accent;
    if(stop)box(g,16,y+9,10,10,hue);
    else for(int k=0;k<7;k++)g.drawFastVLine(17+k,y+7+k,14-2*k,hue);
    const char* action=mesh?(stop?"Stop survey":"Start survey"):(stop?"Stop session":"Start session");
    label(g,38,y+10,166,Tag,action,hue,bg);
    const char* hint=keypad?"CENTER":"TAP / CLICK";
    const C chip=mix(bg,hue,.15f);
    box(g,214,y+5,92,18,chip);
    type(g,214,y+10,92,Tag,hint,white,chip,Centre);
    return;
  }
  if(kind==Adjust){
    const C hue=on?p.accent:mix(white,p.accent,.38f);
    for(int j=0;j<2;j++){
      const int x=j?incX:decX;
      const C c=mix(bg,hue,on?.18f:.10f);
      box(g,x+1,y+3,26,h-6,c);
      if(keypad){
        for(int k=0;k<5;k++){
          int u=x+(j?11+k:15-k);
          g.fillRect(u,y+9+k,2,2,hue);g.fillRect(u,y+17-k,2,2,hue);
        }
      }else{
        g.fillRect(x+9,y+13,10,2,hue);
        if(j)g.fillRect(x+13,y+9,2,10,hue);
      }
    }
    const int valX=decX+stepWidth+1,space=incX-valX-1;
    if(edit)box(g,valX,y+4,space,h-8,p.accent);
    label(g,valX+1,y+10,space-2,Tag,value,edit?p.bg:on?p.accent:white,edit?p.accent:bg,Centre);
    label(g,15,y+10,144,Tag,name,on?p.accent:white,bg);
    return;
  }
  if(kind==Action && name && !strcmp(context,"Review a run")){
    int icon=!strncmp(name,"back to",7)?Back:!strncmp(name,"export",6)?Pin:Disk;
    mark(g,15,y+6,icon,on?p.accent:lilac,bg);
    label(g,39,y+10,251,Tag,name,on?p.accent:white,bg);
    indicator(g,297,y+9,on?p.accent:fog);return;
  }
  if(kind==Action && name && !strcmp(context,"Quick settings") && !strcmp(name,"all settings")){
    glyphIcon(g,13,y+6,4,p.accent,bg);
    label(g,40,y+10,236,Tag,"All settings",white,bg);
    indicator(g,297,y+9,p.accent);return;
  }
  // Mark the existing actions in place. Retain original focus, order and hit rectangles.
  if(kind==Action && (!value || !*value) && name){
    if(!strcmp(context,"Quick reply") && strcmp(name,"share my position")){
      plane(g,14,y+8,on?p.accent:mint,bg);
      label(g,38,y+10,264,Tag,name,on?p.accent:white,bg);
      return;
    }
    if(!strcmp(context,"Message") && !strncmp(name,"message ",8)){
      glyphIcon(g,13,y+6,1,lilac,bg);
      char txt[84];snprintf(txt,sizeof txt,"M%s",name+1);
      label(g,37,y+10,263,Tag,txt,on?p.accent:white,bg);return;
    }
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
    else if(!strcmp(name,"older messages on the sd card")){symbol=Disk;text="Older messages on SD card";}
    else if(!strcmp(name,"share my position")){symbol=Pin;text="Share my position";}
    else if(!strcmp(name,"join a #hashtag channel")){symbol=Mesh;text="Join a #hashtag channel";}
    else if(!strcmp(name,"add private channel (key)")){symbol=Shield;text="Add private channel (key)";}
    else if(!strcmp(name,"send now") || !strcmp(name,"send again") || !strcmp(name,"message a contact") ||
            !strcmp(name,"reply with @mention") || !strcmp(name,"open the chat") || !strcmp(name,"quote into reply") || !strcmp(name,"stop sending it")){
      const bool stop=!strcmp(name,"stop sending it");
      const C c=stop?coral:p.accent;
      if(stop)mark(g,13,y+6,Alert,c,bg);
      else if(!strncmp(name,"send ",5))plane(g,13,y+8,c,bg);
      else glyphIcon(g,13,y+6,!strcmp(name,"message a contact")?1:0,c,bg);
      char txt[40];snprintf(txt,sizeof txt,"%s",name);txt[0]-='a'-'A';
      label(g,37,y+10,263,Tag,txt,stop||on?c:white,bg);return;
    }
    if(symbol>=0){
      mark(g,13,y+6,symbol,p.accent,bg);
      label(g,37,y+10,263,Tag,text,on||primary?p.accent:white,bg);
      return;
    }
  }
  if(kind==Submenu && !strcmp(context,"Outbox") && value && *value){
    const bool waiting=!strcmp(value,"waiting");const C state=waiting?gold:mint;
    plane(g,14,y+8,state,bg);
    const int w=lo(100,length(Tag,value)+14);
    label(g,37,y+10,257-w,Tag,name,on?p.accent:white,bg);
    const C plate=mix(bg,state,.14f);
    box(g,303-w,y+6,w,16,plate);
    type(g,303-w,y+10,w,Tag,value,state,plate,Centre);return;
  }
  int left=15;
  if(kind==Submenu && name && !strcmp(context,"Field")){
    static const char* const tools[]={"antenna test","repeater watch","roll call"};
    const C inks[]={lilac,p.accent,mint};
    for(int i=0;i<3;i++)if(!strcmp(name,tools[i])){toolIcon(g,13,y+6,i,inks[i]);left=37;}
    if(!strcmp(name,"Meshtastic visit")){glyphIcon(g,13,y+6,0,gold,bg);left=37;}
  }
  int right=303;
  if(kind==Submenu){
    for(int j=0;j<5;j++){
      g.fillRect(299+j,y+9+j,2,2,p.accent);g.fillRect(299+j,y+17-j,2,2,p.accent);
    }
    right-=14;
  } else if(kind==Toggle){
    toggle(g,p,274,y+7,enabled);
    type(g,236,y+10,31,Tag,enabled?"ON":"OFF",enabled?mint:fog,bg,Right);
    right=233;
  }
  int available=right-left-1;
  const int f=kind==Info?Text:Tag;
  // A long status goes in the smaller type.
  const int vf=kind==Info && value && length(Tag,value)>available-length(f,name)-12?Text:Tag;
  int vw=value && *value && kind!=Toggle?lo(length(vf,value),hi(available/2,available-length(f,name)-12)):0;
  int vx=right-vw;
  if(vw)label(g,vx,y+10,vw,vf,value,edit?p.bg:kind==Info?white:on?p.accent:fog,edit?p.accent:bg,Right);
  label(g,left,y+10,vx-left-1-(vw?10:0),f,name,kind==Info?fog:on?p.accent:white,bg);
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
    {"trackers/cams","Trackers"},{"brick breaker","Breaker"},{"games and fun","Games, fun"},{"sos & range","SOS, range"},
    {"start a drive","New drive"},{"sweep band","Sweep"},{"mesh paused","Paused"},
    {"range test on","Range on"},{"emergency","Emergency"},{"wigle log","WiGLE log"},{"all tools","All tools"},{"what's new","What's new"}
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
// Keep the rendered tiles, arrows and tap bounds in agreement, including a partial last row.
constexpr int toolWidth=101,toolGap=4,toolY=46;
inline int toolHeight(int count){
  const int rows=(count+2)/3;
  return rows ? (240-42-(rows+1)*toolGap)/rows : 0;
}
inline int toolHit(int x,int y,int count){
  const int height=toolHeight(count);
  if(keypad||height<1||x<toolGap||y<toolY||x>=320||y>=240)return -1;
  x-=toolGap;y-=toolY;
  const int col=x/(toolWidth+toolGap);
  const int i=3*(y/(height+toolGap))+col;
  if(col>2||x%(toolWidth+toolGap)>=toolWidth||y%(height+toolGap)>=height||i>=count)return -1;
  return i;
}
inline int toolMove(int from,int dx,int dy,int count){
  if(count<=0)return 0;
  int row=bound(from/3+dy,0,(count-1)/3),col=bound(from%3+dx,0,2);
  return lo(row*3+col,count-1);
}
template<class G> inline void toolsGrid(G&g,const Theme&t,const deckdraw::Tile*tiles,int n,int focus,float phase){
  const Ink p(t);
  int rows=(n+2)/3;
  if(!rows)return;
  const int tw=toolWidth,th=toolHeight(n);
  for(int i=0;i<n;i++){
    const auto& item=tiles[i];
    const bool on=i==focus;
    int x=toolGap+i%3*(tw+toolGap),y=toolY+i/3*(th+toolGap);
    const C c=on?p.accent:accent(i,p),bg=on?p.active:p.card;
    panel(g,x,y,tw,th,on?p.accent:p.line,bg,on);
    if(item.icon==deckdraw::IC_WIFI)mark(g,x+7,y+(th-15)/2,Wifi,c,bg);
    else deckdraw::icon(g,t,item.icon,x+5,y+(th-20)/2,c,mix(c,white,.24f),phase);
    // Reserve a fixed location for the hardware shortcut. Keep the whole second line for values.
    label(g,x+29,y+5,tw-43,Tag,item.icon==deckdraw::IC_SPECTRUM?"Spectrum":item.title,on?c:white,bg);
    char fit[24];
    tileCaption(item.stat,tw-32,fit,sizeof fit);
    label(g,x+29,y+th-13,tw-32,Text,fit,item.live?mint:fog,bg);
    const char key[2]={char(item.key>='a' && item.key<='z'?item.key-'a'+'A':item.key),0};
    const C keyBg=on?c:mix(bg,c,.14f);
    box(g,x+tw-15,y+3,12,13,keyBg);
    type(g,x+tw-15,y+5,12,Tag,key,on?p.bg:c,keyBg,Centre);
    if(on)g.fillRect(x+2,y+8,2,th-16,c);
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
  int x=6;bx=ex=0;
  const int badge=m.unread?hi(16,length(Tag,m.unread>99?"99+":m.unread>9?"99":"9")+8):0;
  if(m.clock && *m.clock){
    int w=lo(80,length(Tag,m.clock));type(g,x,5,w,Tag,m.clock,white,bg);x+=w+8;
  }
  const int start=x+(badge?badge+4:0);
  auto end=[&](const char*s,C c){
    const int w=length(Tag,s);
    if(rx-w<start)return;
    rx-=w;type(g,rx,5,w,Tag,s,c,bg);rx-=6;
  };
  auto icon=[&](int id,C c){
    if(rx-16<start)return;
    rx-=16;mark(g,rx,1,id,c,bg);rx-=3;
  };
  if(!m.radio)end("NO RF",coral);
  if(m.saver)end("SAVE",gold);else if(m.hold)end("80%",mint);
  if(m.eco)end("ECO",mint);
  if(m.ble)icon(Tooth,m.linked?blue:t.dim);
  if(m.wifi)icon(Wifi,m.connected?mint:t.dim);
  if(m.gps && !m.saver)icon(Pin,m.fix?gold:t.dim);
  const int room=rx-start-(badge?7:0);
  const char* title=m.name && *m.name?m.name:"RabbitMesh";
  if(room>=28){
    int w=lo(130,room);
    label(g,x,5,w,Tag,title,p.accent,bg);
    x+=(printable(title)?lo(w,length(Tag,title)):w)+7;
  }
  if(badge){bx=x;ex=x+badge;count(g,p,ex,2,m.unread,gold);}
}
inline void tripArt(lgfx::LovyanGFX&g,const Theme&t,int y,int h,C bg){
  rmface::skyline(g,t,y,h,82,245,bg);
  rmface::portrait(g,t,16,y+1,47,h-1,0);
}
// Keep these coordinates shared with SettingsGrid::touch.
inline int settingsHit(int x,int y,int top,int off,int total){
  if(x<8||x>=312||y<42||y>=218)return -1;
  int col=(x-8)/155;
  if(col>1||(x-8)%155>=149)return -1;
  int pos=y-46-off;
  const int row=pos<0?-1:pos/58;
  const int tileTop=46+off+58*row;
  if(y<tileTop||y>=tileTop+52||tileTop<42||tileTop+52>218)return -1;
  int k=2*(top+row)+col;
  return k>=0&&k<total?k:-1;
}
template<class G> inline void controlGlyph(G&g,int idx,int x,int y,C a,C bg){
  switch(idx){
    case 0: // head and shoulders
      g.fillCircle(x+7,y+4,4,a);g.fillCircle(x+7,y+4,2,bg);
      g.fillRect(x+3,y+10,9,2,a);g.fillRect(x+1,y+12,13,3,a);break;
    case 1:mark(g,x,y,Radio,a,bg);break;
    case 2:
      for(int k=4;k<=10;k+=6){g.fillRect(x+k,y,2,15,a);g.fillRect(x,y+k,15,2,a);}break;
    case 3:glyphIcon(g,x,y,1,a,bg);break;
    case 4:mark(g,x,y,Tooth,a,bg);break;
    case 5:mark(g,x,y,Wifi,a,bg);break;
    case 6:mark(g,x,y,Pin,a,bg);break;
    case 7:mark(g,x,y,Timer,a,bg);break;
    case 8:g.drawRect(x,y+1,16,11,a);g.fillRect(x+4,y+13,8,2,a);
      g.drawFastHLine(x+3,y+4,5,a);g.drawFastHLine(x+3,y+6,3,a);break;
    case 9:box(g,x,y+1,7,14,lilac);box(g,x+5,y+3,7,12,rose);box(g,x+10,y+5,6,10,a);break;
    case 10:g.fillRect(x,y+5,5,6,a);g.fillTriangle(x+2,y+7,x+8,y+1,x+8,y+14,a);
      g.fillRect(x+10,y+5,2,6,a);g.fillRect(x+14,y+3,1,10,a);break;
    case 11:mark(g,x,y,Alert,a,bg);break;
    case 12:glyphIcon(g,x,y,0,a,bg);break;
    case 13:mark(g,x,y,Signal,a,bg);break;
    case 14:mark(g,x,y,Disk,a,bg);break;
    case 15:g.drawRect(x,y+3,14,10,a);g.fillRect(x+14,y+6,2,4,a);g.fillRect(x+2,y+5,7,6,a);break;
    case 16:glyphIcon(g,x,y,4,a,bg);break;
    default:g.drawCircle(x+7,y+7,7,a);g.fillRect(x+6,y+6,3,6,a);g.fillRect(x+6,y+3,3,2,a);
  }
}
template<class G> inline void setting(G&g,const Theme&t,int i,int x,int y,int w,int h,
                                      const char*name,const char*detail,bool on,bool blocked=false){
  const Ink p(t);
  const C hue=blocked?gold:on?p.accent:accent(i,p);
  C bg=on?p.active:p.card;
  panel(g,x,y,w,h,on?p.accent:p.line,bg,on);
  C plate=mix(bg,hue,.13f);
  box(g,x+7,y+10,31,31,plate);
  g.drawFastHLine(x+12,y+10,21,mix(plate,hue,.4f));
  controlGlyph(g,i,x+15,y+17,hue,plate);
  if(on)g.fillRect(x+2,y+13,2,h-26,p.accent);
  static const char* const cues[]={"Your details","Radio options","Manage","Auto-add","Pair devices","Connections",
    "Receiver","Time zone","Light & sleep","Appearance","Audio","Alerts","Chat options","Readings","Storage",
    "Power","Device options","Version"};
  const char*sub=blocked?"Radio offline":detail&&*detail?detail:i>=0&&i<18?cues[i]:"";
  const int wText=w-49;
  int f=fitting(Head,name,wText);
  label(g,x+44,y+(f==Head?10:12),wText,f,name,on?p.accent:white,bg);
  C state=blocked?gold:!strcmp(sub,"linked")||!strcmp(sub,"on")||!strcmp(sub,"fix")?mint:fog;
  label(g,x+44,y+31,wText-7,Text,sub,state,bg);
  if(on&&!blocked)indicator(g,x+w-12,y+30,p.accent);
}
template<class G> inline void settingsFoot(G&g,const Theme&t,int top,int total){
  const Ink p(t);
  g.fillRect(0,218,320,22,p.bar);g.drawFastHLine(0,218,320,p.line);
  type(g,8,225,123,Tag,keypad?"Center opens":"Tap or drag",white,p.bar);
  for(int k=0;k<9;k++)g.fillRect(133+6*k,227,4,3,k>=top&&k<top+3?p.accent:p.line);
  char line[24];snprintf(line,sizeof line,"%d - %d of %d",top*2+1,lo(total,top*2+6),total);
  type(g,192,225,119,Tag,keypad?"Q   Quick settings":line,p.accent,p.bar,Right);
}
template<class G> inline void quickTile(G&g,const Theme&t,int i,int x,int y,const char*labelName,bool on,bool linked,bool focus){
  const Ink p(t);const int icon[]={5,4,6,10,15,16};
  C c=i==5?p.accent:on&&i<3&&!linked?gold:on?mint:fog;
  C bg=focus?p.active:on?mix(p.card,c,.08f):p.card;
  panel(g,x,y,96,48,focus?p.accent:p.line,bg,focus);
  controlGlyph(g,icon[i],x+9,y+7,c,bg);
  const char*state=i==5?"OPEN":!on?"OFF":i==2?(linked?"FIX":"NO FIX"):i<2?(linked?"LINKED":"ON"):"ON";
  type(g,x+28,y+11,59,Tag,state,c,bg,Right);
  type(g,x+9,y+30,80,Tag,labelName,white,bg);
  if(focus)g.fillRect(x+2,y+9,2,30,p.accent);
}
template<class G> inline void quickSlider(G&g,const Theme&t,int i,const char*name,const char*value,
                                        float pct,bool enabled,bool focused,bool held){
  const Ink p(t);const int y=46+42*i;
  C a=enabled?(i?lilac:p.accent):fog,bg=focused?p.active:p.card;
  panel(g,8,y,304,39,held?gold:focused?p.accent:p.line,bg,held||focused);
  controlGlyph(g,i?10:8,17,y+11,a,bg);
  type(g,46,y+7,144,Tag,name,white,bg);
  type(g,190,y+7,110,Tag,value,a,bg,Right);
  int d=bound(int(pct*256+.5f),0,256);
  g.fillRect(46,y+25,256,4,p.line);
  if(d)g.fillRect(46,y+25,d,4,a);
  for(int k=1;k<16;k++)g.drawFastVLine(46+16*k,y+25,4,bg);
  box(g,46+d-5,y+21,10,12,held?gold:white);
  g.fillRect(46+d-1,y+24,2,6,bg);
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
// Lines measured with the packed display font. Hard line breaks, words and
// a single long identifier all stay within the same inset.
inline const char* line(char *out,int bytes,const char* s,int room,int face=Text){
  if(!s){out[0]=0;return "";}
  int i=0,last=-1,w=0;
  for(;s[i] && s[i]!='\n' && i<bytes-1;++i){
    w+=advance(face,s[i]);
    if(w>room+1 && i)break;
    if(s[i]==' ')last=i;
  }
  if(s[i] && s[i]!='\n' && s[i]!=' ' && last>0)i=last;
  memcpy(out,s,i);out[i]=0;
  s+=i;
  while(*s==' ')++s;
  if(*s=='\n')++s;
  return s;
}
template<class G> inline void notice(G&g,const Theme&t,int y,const char*title,bool priority,bool action){
  const Ink p(t);
  const C fg=priority?gold:p.accent,plate=mix(p.card,fg,.14f);
  panel(g,6,y,308,42,fg,p.card);
  box(g,13,y+7,28,28,plate);
  if(priority){
    g.fillCircle(27,y+20,6,fg);
    g.fillRect(21,y+20,13,5,fg);g.fillRect(19,y+25,17,2,fg);
    g.fillRect(26,y+12,3,3,fg);g.fillRect(26,y+28,3,2,fg);
    g.drawFastVLine(24,y+18,4,plate);
  }
  else glyphIcon(g,19,y+13,0,fg,plate);
  label(g,49,y+7,action?238:253,Tag,title,fg,p.card);
  if(action)for(int j=0;j<5;j++){
    g.fillRect(298+j,y+16+j,2,2,fg);g.fillRect(298+j,y+24-j,2,2,fg);
  }
}
template<class G> inline void button(G&g,const Theme&t,int x,int y,int w,int h,const char*title,C c,bool on){
  const Ink p(t);
  panel(g,x,y,w,h,on?c:p.line,on?c:p.card);
  type(g,x+4,y+(h-8)/2,w-8,Tag,title,on?p.bg:c,on?c:p.card,Centre);
}
template<class G> inline void field(G&g,const Theme&t,const char*hint,const char*shown,
                            int used,int limit,bool secret,bool reveal,bool cursor,bool emoji=false){
  const Ink p(t);
  char a[96],b[96];
  auto tail=line(a,sizeof a,hint,295);
  line(b,sizeof b,tail,295);
  label(g,13,*b?46:54,295,Text,a,fog,p.bg);
  label(g,13,60,295,Text,b,fog,p.bg);
  panel(g,10,74,300,36,p.accent,p.active,true);
  // PromptView owns masking. Never use the original buffer for a preview.
  const int room=secret?245:270;
  // Two bytes, the first 1 or 2, are an emoji (ui.cpp, sanitize): 17 px, never split.
  const auto pair=[](const char*s){return (*s==1||*s==2)&&s[1];};
  int w=0;
  for(const char*s=shown;*s;s+=pair(s)?2:1)w+=pair(s)?17:advance(Head,*s);
  while(*shown && w>room){const bool e=pair(shown);w-=e?17:advance(Head,*shown);shown+=e?2:1;}
  if(printable(shown))type(g,22,86,room,Head,shown,white,p.active);
  else for(int x=22;*shown;){
    if(pair(shown)){drawEmojiGlyph(g,(unsigned char)shown[1]+(*shown==1?-1:253),x,84,1);x+=17;shown+=2;continue;}
    const char c[2]={*shown++,0};
    type(g,x,86,advance(Head,*c)+2,Head,c,white,p.active);x+=advance(Head,*c);
  }
  if(cursor)g.fillRect(24+w,83,2,18,p.accent);
  if(secret){
    const C ec=reveal?p.accent:fog;
    g.drawFastVLine(267,80,24,p.line);
    g.drawEllipse(287,92,11,6,ec);g.fillCircle(287,92,3,ec);
    if(!reveal){g.drawLine(276,99,298,85,ec);g.drawLine(276,100,298,86,p.active);}
  }
  char amount[32];snprintf(amount,sizeof amount,"%d / %d",used,limit);
  const C level=used>=limit?gold:p.accent;
  box(g,12,116,216,7,p.line);
  int fill=limit>0?lo(216,216*used/limit):0;
  if(fill>6)box(g,12,116,fill,7,level);else if(fill>0)g.fillRect(12,117,fill,5,level);
  type(g,232,115,75,Tag,amount,level,p.bg,Right);
  const C night=mix(p.bg,p.card,.34f);
  rmface::skyline(g,t,139,59,74,222,night);
  rmface::portrait(g,t,17,139,46,59,1100);
  const C backing=mix(p.bar,p.card,.54f);
  box(g,69,146,238,44,backing);
  type(g,80,155,217,Tag,secret?(keypad?(reveal?"Up or down to hide":"Up or down to reveal"):
                                (reveal?"Tap the eye to hide":"Tap the eye to reveal")):emoji?(keypad?"Down for emoji":"Tap Emoji, or roll down"):"Enter to save",p.accent,backing);
  type(g,80,173,218,Text,keypad?"Delete on empty cancels":"Use the keyboard to edit",white,backing);
  if(keypad)foot(g,t,emoji?"Down   Emoji":"Delete   Erase","Enter   Save");
  else if(emoji){button(g,t,12,206,92,28,"Cancel",white,false);button(g,t,114,206,92,28,"Emoji",white,false);button(g,t,216,206,92,28,"Save",p.accent,true);}
  else{button(g,t,12,206,142,28,"Cancel",white,false);button(g,t,166,206,142,28,"Save",p.accent,true);}
}
// Preserve the 110 x 26 option rectangles used by ConfirmView::touch.
template<class G> inline int question(G&g,const Theme&t,const char*title,const char*details,bool yes){
  const Ink p(t);
  const char *s=details;
  char buf[96];
  int n=0;
  while(*s && n<11){s=line(buf,sizeof buf,s,270);++n;}
  const int h=hi(128,76+13*n),y=18+(222-h)/2;
  panel(g,10,y,300,h,mix(gold,p.card,.68f),p.card);
  mark(g,23,y+11,Alert,gold,p.card);
  label(g,46,y+13,250,fitting(Head,title,250),title,white,p.card);
  g.drawFastHLine(24,y+32,272,p.line);
  s=details;
  for(int k=0;k<n;k++){
    s=line(buf,sizeof buf,s,270);
    if(k==10 && *s){int end=lo(92,(int)strlen(buf));while(end && length(Text,buf)>251)buf[--end]=0;strcpy(buf+end,"...");}
    type(g,25,y+40+13*k,270,Text,buf,white,p.card);
  }
  const int by=y+h-34;
  button(g,t,40,by,110,26,"No",coral,!yes);
  button(g,t,170,by,110,26,"Yes",mint,yes);
  return by;
}
template<class G> inline void mapKeys(G&g,const Theme&t,int x,int y,int w,int i){
  const Ink p(t);const C fg=i==2?p.accent:white;
  panel(g,x,y,w,w,i==2?p.accent:p.line,p.card);
  const int cx=x+w/2,cy=y+w/2;
  if(i<2){
    g.fillRect(cx-8,cy-1,17,3,fg);
    if(!i)g.fillRect(cx-1,cy-8,3,17,fg);
  }else{
    g.drawCircle(cx,cy,8,fg);g.fillCircle(cx,cy,3,fg);
    for(int k=-1;k<=1;k+=2){
      g.fillRect(cx+9*k-2,cy-1,5,3,fg);g.fillRect(cx-1,cy+9*k-2,3,5,fg);
    }
  }
}
} // namespace rmui
#else
#define RM_SYSTEM_UI 0
#endif
