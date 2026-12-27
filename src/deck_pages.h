// T-Deck and M9 rendering adapters for the existing tool models.
#pragma once
#include "deck_ui.h"
#if RM_TOOLS_UI
namespace tooldraw {
template<class G> inline void fitName(G&,const char*,int,int,int);
}
namespace rmtools {
inline const char* toggleHint(bool on){
  if(keypad)return on?"Center to stop":"Center to start";
  return on?"Press to stop":"Press to start";
}
// Preserve native fallback fonts for names that need them.
template<class G> inline void nameLine(G&g,int x,int y,int w,int font,const char*s,C color,C bg){
  for(const unsigned char* a=(const unsigned char*)s; *a; a++)if(*a>126){
    g.setFont(&fonts::Font2);g.setTextColor(color,bg);
    tooldraw::fitName(g,s,x,y-3,w);
    return;
  }
  type(g,x,y,w,font,s,color,bg);
}
template<class G> inline void foot(G&g,const Ink&p,const char* words){
  box(g,5,219,310,20,p.active);
  type(g,7,225,306,Tag,words,p.accent,p.active,Centre);
}
template<class G> inline void alert(G&g,const Ink&p,int y,unsigned count){
  char s[72];
  snprintf(s,sizeof s,"%u tracker%s may be following you",count,count==1?"":"s");
  const C fill=mix(p.bg,coral,.18f);
  box(g,5,y,310,22,fill);mark(g,12,y+3,Alert,coral,fill);
  type(g,35,y+7,274,Tag,s,white,fill);
}
template<class G> inline void stat3(G&g,const Ink&p,int i,int y,int icon,C key,const char* label,
                                    uint32_t count,const char* note,bool on=true,bool warn=false){
  int x=5+105*i;
  panel(g,x,y,100,59,p.line,p.card);
  mark(g,x+7,y+5,icon,key,p.card);type(g,x+26,y+9,69,Tag,label,white,p.card);
  char b[20]; snprintf(b,sizeof b,"%lu",(unsigned long)count);
  number(g,x+8,y+24,84,on?b:"Off",on?white:fog,p.card);
  type(g,x+8,y+44,84,Text,on?note:"Disabled",warn?gold:fog,p.card);
}
template<class G,class M> inline void tripStart(G&g,const Ink&p,const M&m){
  title(g,p,"Drive",Drive,p.accent,"BEFORE YOU GO",fog);
  const int marks[]={Pin,Mesh,Wifi,Cam,Watch};
  const char*labels[]={"TRIP","MESH","WIFI + BT","CAMERAS","WATCH"};
  const C colors[]={mint,lilac,blue,gold,rose};
  const char* notes[]={"Distance, time and route","Coverage at each stop","Device and network log",
    m.camMap?"Mapped cameras on route":"C for map update over WiFi","Nearby devices and alerts"};
  panel(g,5,46,310,116,p.line,p.card);
  for(int i=0;i<5;i++){
    int y=49+22*i;
    mark(g,13,y+3,marks[i],colors[i],p.card);
    type(g,36,y+6,68,Tag,labels[i],white,p.card);
    type(g,110,y+6,195,Text,notes[i],i==3&&!m.camMap?gold:fog,p.card);
  }
  if(!m.needsMet)type(g,9,168,302,Tag,m.needs,gold,p.bg);
  else if(m.last[0])g.drawFastHLine(9,173,302,p.line);
  if(m.last[0]){
    type(g,9,184,302,Tag,"LAST DRIVE",p.accent,p.bg);
    type(g,9,199,302,Text,m.last,fog,p.bg);
  }
  if(!m.last[0] && m.needsMet){
    mark(g,13,181,Timer,p.accent,p.bg);
    type(g,36,184,272,Text,"Your last trip will appear here.",fog,p.bg);
  }
  foot(g,p,keypad?"Center to start driving":"Press to start driving");
}
template<class G,class M> inline void driving(G&g,const Theme&t,const M&m){
  Ink p(t);
  if(m.page==M::IDLE){tripStart(g,p,m);return;}
  char a[96],b[56];
  snprintf(a,sizeof a,"LIVE    %s",m.time);
  title(g,p,"Drive",Drive,p.accent,a,mint);
  panel(g,5,46,310,62,p.line,p.card);
  g.drawFastVLine(155,54,46,p.line);
  type(g,14,53,131,Tag,"DISTANCE",p.accent,p.card);
  char value[20]; snprintf(value,sizeof value,"%s",m.dist);
  char* unit=strchr(value,' '); if(unit)*unit++=0;
  int f=fitting(Big,value,unit?98:134);
  number(g,13,68,unit?98:134,value,white,p.card,f);
  if(unit)type(g,lo(114,19+length(f,value)),68+cap(f)-8,35,Tag,unit,fog,p.card);
  snprintf(a,sizeof a,"%s moving",m.moving);
  type(g,14,93,134,Text,a,fog,p.card);
  type(g,166,53,140,Tag,"MESH COVERAGE",lilac,p.card);
  unsigned long percent=m.stops?(unsigned long)((100ull*m.answered+m.stops/2)/m.stops):0;
  snprintf(a,sizeof a,"%lu%%",percent);
  number(g,166,68,64,!m.meshOn?"Off":m.stops?a:"--",white,p.card);
  rail(g,232,73,71,6,lilac,p.line,m.meshOn?m.answered:0,m.stops);
  snprintf(b,sizeof b,"%lu/%lu stops",(unsigned long)m.answered,(unsigned long)m.stops);
  if(m.newRep)snprintf(a,sizeof a,"%s   +%lu new",b,(unsigned long)m.newRep);
  else snprintf(a,sizeof a,"%s",b);
  type(g,166,93,141,Text,m.meshOn?a:"Survey off",fog,p.card);
  snprintf(a,sizeof a,"%lu open",(unsigned long)m.open);
  stat3(g,p,0,112,Wifi,blue,"WIFI",m.wifi,a,m.wifiOn);
  stat3(g,p,1,112,Tooth,lilac,"BT",m.bt,"Devices",m.wifiOn);
  stat3(g,p,2,112,Cam,gold,"CAMERAS",m.cams,m.camMap?"This drive":"No map",true,!m.camMap);
  const bool issues=!m.needsMet||m.skipped[0];
  int y=174;
  if(m.following){alert(g,p,y,m.following);y+=23;}
  if(!issues || !m.following){
    const int r=issues||m.following?y+2:y+12;
    if(!issues && !m.following)box(g,5,175,310,39,p.card);
    C fill=issues||m.following?p.bg:p.card;
    mark(g,12,r,Watch,gold,fill);
    type(g,34,r+3,50,Tag,"WATCH",gold,fill);
    // Too long for one line: the box has room for a second, broken after a comma.
    int cut=0;
    if(!issues && !m.following && length(Text,m.watch)>223){
      char part[sizeof m.watch];
      for(int i=0;m.watch[i];i++)if(m.watch[i]==','){
        memcpy(part,m.watch,i+1);part[i+1]=0;
        if(length(Text,part)<=223)cut=i+1;
      }
    }
    if(cut){
      memcpy(a,m.watch,cut);a[cut]=0;
      type(g,85,r-3,223,Text,a,white,fill);
      type(g,85,r+10,223,Text,m.watch+cut+(m.watch[cut]==' '),white,fill);
    } else type(g,85,r+3,223,Text,m.watch[0]?m.watch:"No flags",white,fill);
    y=r+16;
  }
  if(!m.needsMet){type(g,8,y,304,Text,m.needs,gold,p.bg);y+=11;}
  if(m.skipped[0]){
    snprintf(a,sizeof a,"Skipped  %s",m.skipped);
    type(g,8,y,304,Text,a,gold,p.bg);
  }
  foot(g,p,keypad?"Center to stop and review trip":"Press to stop and review trip");
}
// All counters, filenames and availability states come from the existing summary model.
template<class G,class M> inline void driveSummary(G&g,const Theme&t,const M&m){
  Ink p(t);
  char s[96],b[48];
  title(g,p,"Drive summary",Drive,p.accent,m.time,mint);
  panel(g,5,46,310,49,p.line,p.card);
  g.drawFastVLine(155,52,37,p.line);
  type(g,14,51,132,Tag,"DISTANCE",p.accent,p.card);
  number(g,14,63,132,m.dist,white,p.card);
  snprintf(s,sizeof s,"%s moving",m.moving);
  type(g,14,82,132,Text,s,fog,p.card);
  type(g,166,51,140,Tag,"MESH COVERAGE",lilac,p.card);
  unsigned long pct=m.stops?(unsigned long)((100ull*m.answered+m.stops/2)/m.stops):0;
  snprintf(s,sizeof s,"%lu%%",pct);
  number(g,166,63,62,m.stops?s:"--",white,p.card);
  rail(g,232,68,71,6,lilac,p.line,m.answered,m.stops);
  snprintf(b,sizeof b,"%lu/%lu stops",(unsigned long)m.answered,(unsigned long)m.stops);
  if(m.newRep)snprintf(s,sizeof s,"%s   +%lu new",b,(unsigned long)m.newRep);
  else snprintf(s,sizeof s,"%s",b);
  type(g,166,82,141,Text,s,fog,p.card);
  const int marks[]={Wifi,Tooth,Cam};
  const char* labels[]={"WIFI","BT","CAMERAS"};
  const C colors[]={blue,lilac,gold};
  const uint32_t counts[]={m.wifi,m.bt,m.cams};
  for(int i=0;i<3;i++){
    int x=5+i*105;
    panel(g,x,99,100,40,p.line,p.card);
    mark(g,x+7,102,marks[i],colors[i],p.card);
    type(g,x+26,106,68,Tag,labels[i],white,p.card);
    snprintf(s,sizeof s,"%lu",(unsigned long)counts[i]);
    if(i==0){
      snprintf(b,sizeof b,"%lu open",(unsigned long)m.open);
      if(length(Value,s)+length(Text,b)<=83){
        number(g,x+8,120,85,s,white,p.card);
        type(g,x+8,125,86,Text,b,fog,p.card,Right);
      }else{
        snprintf(s,sizeof s,"%lu / %lu open",(unsigned long)m.wifi,(unsigned long)m.open);
        type(g,x+7,123,86,Text,s,white,p.card);
      }
    }else number(g,x+8,120,85,s,white,p.card);
  }
  const C note=m.following?coral:gold;
  mark(g,8,142,Watch,note,p.bg);
  type(g,29,146,47,Tag,"WATCH",note,p.bg);
  if(m.following)snprintf(s,sizeof s,"%u alerts   %s",(unsigned)m.following,m.watch);
  else snprintf(s,sizeof s,"%s",m.watch[0]?m.watch:"No flags");
  type(g,81,146,230,Text,s,white,p.bg);
  box(g,5,160,310,56,p.card);
  bool canReview=false;
  int row=0;
  for(int i=0;i<lo(5,m.nFiles);i++){
    const char* entry=m.files[i];
    if(entry[0]=='#'){canReview=true;continue;}
    if(!strncmp(entry,"wigle",5))canReview=true;
    if(row>=4)continue;
    int y=165+13*row++;
    const char* file=strchr(entry,' ');
    if(!file){type(g,13,y,294,Text,entry,white,p.card);continue;}
    char tag[10]={};
    memcpy(tag,entry,lo(9,int(file-entry)));
    while(*file==' ')file++;
    type(g,13,y,54,Tag,tag,p.accent,p.card);
    nameLine(g,71,y,234,Text,file,white,p.card);
  }
  if(!row){
    mark(g,13,178,Disk,gold,p.card);
    type(g,38,171,265,Tag,"NO FILES SAVED",gold,p.card);
    type(g,38,190,265,Text,m.needs[0]?m.needs:"No log available",white,p.card);
  }
  foot(g,p,canReview?(keypad?"Center to view results":"Press to view results"):"Back to Drive");
}
// Keep the native title, all three tab boundaries and five 30 px touch rows.
template<class G,class M> inline void results(G&g,const Theme&t,const M&m){
  const Ink p(t);
  g.fillRect(0,42,320,198,p.bg);
  const char* names[]={"WiFi","Open","Bluetooth"};
  char s[48];
  for(int i=0;i<3;i++){
    int x=4+106*i;
    bool selected=i==m.list;
    C bg=selected?p.active:p.card;
    panel(g,x,44,100,19,selected?p.accent:p.line,bg,selected);
    snprintf(s,sizeof s,"%s  %lu",names[i],(unsigned long)m.count[i]);
    type(g,x+3,49,94,Tag,s,selected?p.accent:i==1?gold:white,bg,Centre);
  }
  int w=m.pos[0]?lo(91,length(Tag,m.pos)+6):0;
  nameLine(g,8,67,304-w,Text,m.status,fog,p.bg);
  if(w)type(g,312-w,67,w,Tag,m.pos,p.accent,p.bg,Right);
  if(!m.nRows){
    panel(g,5,98,310,69,p.line,p.card);
    mark(g,151,111,Disk,p.accent,p.card);
    type(g,11,140,298,Tag,m.empty[0]?m.empty:"No results",white,p.card,Centre);
  }
  for(int i=0;i<lo(5,m.nRows);i++){
    const auto& r=m.rows[i];
    const int y=78+30*i;
    bool selected=i==m.sel;
    C bg=selected?p.active:p.card;
    panel(g,5,y,310,28,selected?p.accent:p.line,bg,selected);
    mark(g,12,y+6,r.ble?Tooth:Wifi,r.ble?lilac:blue,bg);
    nameLine(g,34,y+4,r.open?173:223,Tag,r.name,white,bg);
    if(r.open)type(g,211,y+5,43,Tag,"OPEN",gold,bg,Right);
    snprintf(s,sizeof s,"%d",r.rssi);
    type(g,258,y+4,46,Tag,s,r.weak?fog:white,bg,Right);
    nameLine(g,34,y+16,270,Text,r.sub,fog,bg);
  }
  type(g,6,230,308,Tag,!m.nRows?(keypad?"Left or right to switch tabs":"Tap a tab to change lists"):
      keypad?"Left or right for tabs     Center for details":"Tap tabs or press for details",p.accent,p.bg,Centre);
}
inline int watchStart(int sel,int n,int visible){return bound(sel-visible+1,0,hi(0,n-visible));}
template<class G,class M> inline void watchPage(G&g,const Theme&t,const M&m){
  Ink p(t); char a[50];
  title(g,p,"Watch",Watch,gold,m.source,m.live?mint:fog);
  const C colors[]={fog,gold,blue,lilac,rose,mint,coral};
  const int marks[]={Watch,Cam,TagMark,Shield,Radio,Drone,Alert};
  const char* labels[]={"CAMS","TAGS","ROOM","GEAR","DRONES"};
  for(int i=0;i<5;i++){
    int x=5+63*i;
    panel(g,x,46,58,40,p.line,p.card);
    type(g,x+1,52,56,Tag,labels[i],m.n[i+1]?colors[i+1]:fog,p.card,Centre);
    snprintf(a,sizeof a,"%lu",(unsigned long)m.n[i+1]);
    int f=fitting(Value,a,54);
    type(g,x+2,65,54,f,a,m.n[i+1]?white:fog,p.card,Centre);
  }
  if(m.following)alert(g,p,90,m.following);
  int top=m.following?119:94, visi=m.following?4:5;
  int start=watchStart(m.sel,m.nRows,visi);
  type(g,9,top,130,Tag,"AROUND YOU",p.accent,p.bg);
  if(m.nRows){
    if(keypad)type(g,105,top,125,Tag,"Center for details",fog,p.bg,Centre);
    snprintf(a,sizeof a,"%d / %d",m.sel+1,m.nRows);
    type(g,202,top,108,Tag,a,fog,p.bg,Right);
  }else{
    type(g,10,150,300,Head,"Nothing heard yet",white,p.bg,Centre);
    type(g,8,172,304,Text,m.live?"New items will appear here":"Not listening: start it from the Watch menu",fog,p.bg,Centre);
  }
  for(int j=0;j<visi && start+j<m.nRows;j++){
    const auto&r=m.rows[start+j];
    const bool selected=start+j==m.sel;
    C fill=selected?p.active:p.card;
    int group=bound(r.group,0,6);
    C ic=r.follow?coral:r.mine?fog:colors[group];
    int y=top+14+26*j;
    box(g,5,y,310,24,fill);
    if(selected)g.fillRect(5,y+2,3,20,p.accent);
    mark(g,13,y+4,marks[group],ic,fill);
    int kw=lo(136,length(Head,r.kind));
    type(g,35,y+6,kw,Head,r.kind,r.mine?fog:white,fill);
    int sx=35+kw+9;
    if(r.sub[0])nameLine(g,sx,y+8,237-sx,Text,r.sub,fog,fill);
    if(r.follow)chip(g,246,y+4,60,"ALERT",coral,fill);
    else{
      if(r.agoS==0)snprintf(a,sizeof a,"Now");
      else if(r.agoS<60)snprintf(a,sizeof a,"%lus",(unsigned long)r.agoS);
      else snprintf(a,sizeof a,"%lum",(unsigned long)(r.agoS/60));
      type(g,241,y+8,43,Text,a,fog,fill,Right);bars(g,291,y+6,r.rssi,ic,fill);
    }
  }
}
template<class G,class M> inline void wireless(G&g,const Theme&t,const M&m){
  Ink p(t);char a[56],b[48];
  snprintf(a,sizeof a,"LIVE    %s",m.time);
  title(g,p,"WiFi + BT",Wifi,p.accent,m.on?a:"STOPPED",m.on?mint:fog);
  snprintf(a,sizeof a,"%lu open",(unsigned long)m.openN);
  stat3(g,p,0,46,Wifi,blue,"WIFI",m.wifiN,a,m.wifiOn);
  snprintf(a,sizeof a,"%lu nearby",(unsigned long)m.bleNow);
  stat3(g,p,1,46,Tooth,lilac,"BT",m.bleN,a,m.bleOn);
  stat3(g,p,2,46,Disk,m.fileOk?mint:gold,"SAVED",m.rows,m.fileOk?(m.fix?"Rows":"GPS pending"):"No log",true,!m.fileOk||!m.fix);
  type(g,8,111,105,Tag,m.gps,m.fix?mint:gold,p.bg);
  type(g,114,111,197,Text,m.file,m.fileOk?fog:gold,p.bg,Right);
  int y=126;
  for(int i=0;i<lo(3,m.nNotes);i++){
    const bool quiet=m.notes[i][0]=='#';
    type(g,8,y,304,Text,m.notes[i]+(quiet?1:0),quiet?fog:gold,p.bg);y+=12;
  }
  type(g,8,y,120,Tag,"LATEST",p.accent,p.bg);
  snprintf(b,sizeof b,"%lu WiFi nearby",(unsigned long)m.wifiNow);
  type(g,138,y,173,Text,m.wifiOn?b:"WiFi off",fog,p.bg,Right);
  y+=13;
  if(!m.nRecent)type(g,6,y+12,308,Text,m.on?"No recent devices":"No recent readings",fog,p.bg,Centre);
  for(int j=0;j<m.nRecent && y+18<=218;j++,y+=20){
    const auto&r=m.recent[j];
    const C ic=r.kind==2?lilac:r.kind==1?gold:blue;
    C fill=j%2?p.bar:p.card;
    box(g,5,y,310,19,fill);
    mark(g,11,y+2,r.kind==2?Tooth:Wifi,ic,fill);
    // The end of the detail is what matters most ("flock camera", "AirTag"): a long one
    // takes the room the name leaves, then room from the name.
    int sx=171;
    const int need=length(Text,r.sub);
    if(need>78){
      const int name=lo(133,length(Tag,r.name));
      sx=bound(249-need,lo(32+name+8,112),171);
    }
    nameLine(g,32,y+5,sx-38,Tag,r.name,white,fill);
    nameLine(g,sx,y+5,249-sx,Text,r.sub,r.kind==1?gold:fog,fill);
    snprintf(a,sizeof a,"%d",r.rssi);type(g,253,y+5,30,Tag,a,white,fill,Right);
    bars(g,291,y+3,r.rssi,ic,fill);
  }
  foot(g,p,toggleHint(m.on));
}
template<class G,class M> inline int meterPage(G&g,const Theme&t,const M&m){
  const Ink p(t);char a[64];
  snprintf(a,sizeof a,"%lus ago",(unsigned long)m.agoS);
  title(g,p,"Fox Hunt",Fox,rose,m.have?a:"Waiting",m.fresh?mint:fog);
  const char* labels[]={"SIGNAL","REPEATER","WIFI","BT"};
  for(int i=0;i<4;i++){
    int x=4+i*79;
    C b=i==m.mode?p.active:p.bar;
    box(g,x,44,75,19,b);
    if(i==m.mode)g.fillRect(x+3,61,69,2,p.accent);
    type(g,x+1,49,73,Tag,labels[i],i==m.mode?p.accent:fog,b,Centre);
  }
  panel(g,5,67,310,75,p.line,p.card);
  int free=m.pos[0]?204:290;
  nameLine(g,13,74,free,Head,m.target,white,p.card);
  type(g,220,76,86,Text,m.pos,fog,p.card,Right);
  if(m.have)snprintf(a,sizeof a,"%d",m.avg);
  else strcpy(a,"--");
  number(g,13,95,86,a,m.have&&m.fresh?white:fog,p.card,Big);
  type(g,17+lo(86,length(Big,a)),107,42,Tag,"dBm",fog,p.card);
  if(m.have){
    if(m.fresh)chip(g,210,96,95,m.trend>0?"STRONGER":m.trend<0?"WEAKER":"STEADY",m.trend>0?mint:m.trend<0?gold:blue,p.card);
    else chip(g,210,96,95,"STALE",gold,p.card);
    snprintf(a,sizeof a,"Last  %d dBm",m.last);
    type(g,14,125,141,Text,a,fog,p.card);
    if(m.peak>-200)snprintf(a,sizeof a,"Peak  %d dBm",m.peak);else strcpy(a,"Peak  --");
    type(g,162,125,143,Text,a,fog,p.card,Right);
  } else type(g,14,125,292,Text,m.wait,fog,p.card);
  const int n=m.have?bound(int(m.level*38+.5f),0,38):0;
  for(int i=0;i<38;i++){
    C c=m.fresh?mix(turquoise,lilac,i/37.f):fog;
    g.fillRect(9+8*i,148,6,12,i<n?c:p.line);
  }
  if(m.have && m.peakLevel>0)g.fillRect(9+bound(int(m.peakLevel*302),0,300),146,2,16,white);
  // Keep the native fixed-height direction pane and touch tab coordinates intact.
  g.fillRect(0,166,320,36,t.bg);
  type(g,8,206,304,Text,m.note,m.noteWarn?gold:fog,p.bg);
  foot(g,p,m.sound?"M Mode   < > Target   S Mute   P Reset peak":"M Mode   < > Target   S Sound   P Reset peak");
  return 166;
}


// Two companion views use the exact data already supplied to the old tables.
template<class G> inline void quad(G&g,const Ink&p,int i,const char* caption,C c,const char* value){
  int x=5+79*i;
  panel(g,x,46,73,42,p.line,p.card);
  type(g,x+1,52,71,Tag,caption,c,p.card,Centre);
  int f=fitting(Value,value,67);
  type(g,x+3,67,67,f,value,white,p.card,Centre);
}
template<class G,class M,class Color> inline void meshPage(G&g,const Theme&t,const M&m,Color quality){
  Ink p(t); char a[84];
  snprintf(a,sizeof a,"LIVE    %s",m.time);
  title(g,p,"Wardrive",Mesh,p.accent,m.on?a:"STOPPED",m.on?mint:fog);
  const uint32_t v[]={m.probes,m.answered,m.dead,m.newFound};
  const C ink[]={white,mint,m.dead?coral:fog,lilac};
  const char* labels[]={"STOPS","ANSWERS","MISSED","NEW"};
  for(int i=0;i<4;i++){
    snprintf(a,sizeof a,"%lu",(unsigned long)v[i]);
    quad(g,p,i,labels[i],ink[i],a);
  }
  type(g,8,94,195,Text,m.probe,white,p.bg);
  type(g,205,94,107,Tag,m.gps,m.fix?mint:gold,p.bg,Right);
  type(g,8,108,176,Text,m.file,m.fileOk?fog:gold,p.bg);
  snprintf(a,sizeof a,"Map  %s",m.colour);type(g,188,108,124,Text,a,fog,p.bg,Right);
  int y=122;
  if(m.newFound || m.dropped){
    if(m.newFound){
      type(g,8,y,28,Tag,"New",lilac,p.bg);
      nameLine(g,38,y,138,Text,m.newName,fog,p.bg);
    }
    if(m.dropped){
      snprintf(a,sizeof a,"%lu not counted",(unsigned long)m.dropped);
      type(g,178,y,134,Text,a,gold,p.bg,Right);
    }
    y+=15;
  }
  if(m.note[0]){type(g,8,y,304,Text,m.note,gold,p.bg);y+=14;}
  type(g,8,y,132,Tag,"SNR (dB)",p.accent,p.bg);
  type(g,143,y,59,Tag,"HEARS US",fog,p.bg,Right);
  type(g,205,y,57,Tag,"WE HEAR",fog,p.bg,Right);
  type(g,266,y,44,Tag,"STOPS",fog,p.bg,Right);
  y+=14;
  if(!m.nNodes)type(g,8,y+9,304,Text,m.on?"No replies yet":"Survey stopped",fog,p.bg,Centre);
  int n=lo(m.nNodes,(219-y)/18);
  for(int i=0;i<n;i++,y+=18){
    const auto& row=m.nodes[i];
    const C bg=i%2?p.bar:p.card;
    g.fillRect(5,y,310,17,bg);
    g.fillRect(7,y+2,3,13,quality(row.link));
    nameLine(g,16,y+4,124,Text,row.name,white,bg);
    auto signal=[&](int right,bool has,float value){
      if(has)snprintf(a,sizeof a,"%+.1f",value);else strcpy(a,"--");
      type(g,right-53,y+4,53,Text,a,has?quality(value):fog,bg,Right);
    };
    signal(202,row.hasUs,row.hearsUs);signal(262,row.hasWe,row.weHear);
    snprintf(a,sizeof a,"%u",unsigned(row.seen));
    type(g,268,y+4,42,Tag,a,white,bg,Right);
  }
  int extra=m.nNodes-n+m.more;
  if(extra>0)snprintf(a,sizeof a,"%s       +%d more",toggleHint(m.on),extra);
  else snprintf(a,sizeof a,"%s",toggleHint(m.on));
  foot(g,p,a);
}

// Preserve both independent series: packet index on the solid trace, periodic samples
// on the dashed trace. Their horizontal axes are explicitly not wall-clock time.
template<class G,class M> inline void radioPage(G&g,const Theme&t,const M&m,const char* hint){
  Ink p(t);char a[72];
  title(g,p,"Radio",Radio,mint,hint,fog);
  if(m.heard)snprintf(a,sizeof a,"%d",m.rssi);else strcpy(a,"--");
  quad(g,p,0,"RSSI",turquoise,a);
  if(m.radio[0])snprintf(a,sizeof a,"%d",m.noise);else strcpy(a,"--");
  quad(g,p,1,"NOISE",lilac,a);
  if(m.heard)snprintf(a,sizeof a,"%+.1f",m.marginDb);else strcpy(a,"--");
  quad(g,p,2,"MARGIN",!m.heard?fog:m.marginDb>=5?mint:m.marginDb>=0?gold:coral,a);
  snprintf(a,sizeof a,"%d",m.perMin);
  quad(g,p,3,"PKT/MIN",white,a);
  panel(g,5,92,310,78,p.line,p.card);
  type(g,12,98,80,Tag,"dBm",fog,p.card);
  type(g,91,98,215,Text,m.radio,white,p.card,Right);
  int low=-125,high=-60;
  for(int k=0;k<2;k++){
    const auto* s=k?m.noiseS:m.rssiS;
    if(s&&s->n){int16_t l,h;s->range(l,h);low=lo(l,low);high=hi(h,high);}
  }
  low-=5;high+=5;
  auto ypos=[&](int value){return 162-(value-low)*48/(high-low);};
  for(int i=0;i<3;i++){
    int v=low+(high-low)*i/2,y=ypos(v);
    snprintf(a,sizeof a,"%d",v);
    type(g,9,y-4,30,Text,a,fog,p.card,Right);
    for(int x=45;x<305;x+=5)g.drawFastHLine(x,y,2,p.line);
  }
  for(int k=0;k<2;k++){
    const auto*s=k?m.noiseS:m.rssiS;
    if(!s || !s->n)continue;
    int px=0,py=0;
    for(int i=0;i<s->n;i++){
      int x=s->n>1?45+260*i/(s->n-1):305,y=ypos(s->at(i));
      if(i){
        if(k==0){
          for(int j=px;j<x;j++){
            int yy=py+(y-py)*(j-px)/(x-px);
            g.drawFastVLine(j,yy,163-yy,mix(p.card,turquoise,.17f));
          }
          g.drawLine(px,py,x,y,turquoise);
        }else{
          for(int j=px;j<x;j++)if(j%6<4)g.drawFastVLine(j,py+(y-py)*(j-px)/(x-px),2,lilac);
        }
      }
      px=x;py=y;
    }
    g.fillCircle(px,py,2,k?lilac:white);
  }
  if(!m.heard)type(g,50,125,245,Tag,"Waiting for a packet",white,p.card,Centre);
  type(g,8,175,109,Tag,"LATEST",p.accent,p.bg);
  type(g,118,175,192,Text,"RSSI / noise in dBm, margin in dB",fog,p.bg,Right);
  for(int i=0;i<m.nRows && i<4;i++){
    const auto&r=m.rows[i];const int y=187+i*13;
    const C bg=m.sel==i?p.active:i%2?p.bar:p.card;
    g.fillRect(5,y,310,13,bg);
    if(m.sel==i)g.fillRect(5,y,2,13,p.accent);
    type(g,10,y+2,18,Tag,r.tx?"TX":"RX",r.tx?lilac:r.snr4>=0?mint:r.snr4>=-20?gold:coral,bg);
    type(g,31,y+2,279,Text,r.text,white,bg);
  }
}
} // namespace rmtools
#endif
