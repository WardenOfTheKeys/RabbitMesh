// Example models only. These strings and test data stay out of the firmware.
#include <array>
#include <cassert>
#include <cstdio>
#include <string>
#include <vector>
#include "drive_core.h"
#include "themes.h"
#include "rabbitmesh_ui.h"
#include "rabbitmesh_splash.h"
#include "rabbitmesh_face_draw.h"
#include "deck_front.h"
#include "tool_draw.h"
#include "rabbitmesh_pages.h"
#if !RM_SYSTEM_UI || !RM_THEMED_BOOT
#error Use a supported RabbitMesh handheld profile
#endif
using namespace rmtools;
int drawUtf8(lgfx::LovyanGFX&,const char*,int x,int,int){return x;}
static LGFX g;
static Theme t;
static std::string dir;
static std::vector<uint16_t> systemBar;
static void prepare(int theme,bool clock,uint16_t n=0,bool inLock=false){
  t.apply(g,THEMES[6+theme].palette,THEMES[6+theme].style);
  t.scene=THEMES[6+theme].scene;
  std::fill(g.px.begin(),g.px.end(),t.bg);
  g.fillRect(0,0,320,17,t.panel);g.drawFastHLine(0,17,320,t.line);
  int a,b;
  rmui::Bar bar={"RabbitMesh",clock?"09:41":"","87%",n,false,false,false,true,true,true,false,false,true,true};
  rmui::status(g,t,bar,inLock?251:231,a,b);
  if(!inLock)bars(g,234,3,-48,t.green,t.panel);
  type(g,255,5,32,Tag,"87%",t.txt,t.panel,Right);
  g.drawRect(291,4,21,10,t.txt);g.fillRect(312,7,2,4,t.txt);g.fillRect(293,6,15,6,mint);
  systemBar.assign(g.px.begin(),g.px.begin()+18*320);
}
static void save(std::string name,bool check=true){
  assert(g.px.size()==320*240);
  if(check)assert(std::equal(systemBar.begin(),systemBar.end(),g.px.begin()));
  FILE*f=fopen((dir+"/"+name+".ppm").c_str(),"wb");assert(f);
  fprintf(f,"P6\n320 240\n255\n");
  for(uint16_t c:g.px){
    const uint8_t p[]={(uint8_t)((c>>11)*255/31),(uint8_t)(((c>>5)&63)*255/63),(uint8_t)((c&31)*255/31)};
    assert(fwrite(p,1,3,f)==3);
  }
  assert(!fclose(f));
}
static void locked(int theme,unsigned ms,const char*line="",int typed=99,int lift=0,bool birthday=false){
  prepare(theme,false,0,true);
  const char* dates[]={"Sun, Dec 27","Sun, Dec 27","Sun, Dec 27","Sat, Oct 31","Thu, Nov 26","Fri, Dec 25","Thu, Dec 31","Sun, Apr 5","Sat, Jul 4"};
  rmface::Lock m={"09:41",dates[theme],line,"",ms,0,typed,lift,true,false,false,false,
                  lift>0,false,typed<14 && ms%200<100,birthday,true,false};
  rmface::lock(g,t,m);
  for(int i=0;i<3;i++)g.fillRect(286+7*i,39-i*5,5,6+i*5,t.green);
  g.drawRect(307,24,5,21,t.greenDim);
}
static void messages(bool home,int id=0,uint32_t ms=1400){
  prepare(id,!home,3);
  if(home)rmui::homeTop(g,t,"09:41","Sun Dec 27",38,true,true,ms);
  else rmui::inboxTop(g,t,3,3,"");
  int h=home?34:44,y=home?65:42;
  rmui::recent(g,t,y,h,!home,"Harbor Mesh",10,"We are back on the air.","now",2,false);
  rmui::recent(g,t,y+h,h,false,"Scout",1,"Meet at the pier?","4m",1,true);
  rmui::recent(g,t,y+2*h,h,false,"Relay North",2,"Battery check looks good.","18m",0,false,"Muted");
  if(home)rmui::dock(g,t,0,3);
  else {
    rmui::recent(g,t,y+3*h,h,false,"New message",rmui::ComposeRow,"Start a chat or join a channel","",0,false);
    rmui::foot(g,t,"Type to find a chat",keypad?"Center  Open":"Tap or click to open");
  }
}
static void tools(){
  prepare(0,true);Front m;
  m.level=7;m.into=45;m.cost=100;m.tick=18;m.lastTrip=true;m.radioOn=true;m.wifiOn=true;
  m.wifi=412;m.watch=18;m.bt=96;m.stops=83;m.answered=61;m.frequency=910.525f;m.load=12;
  strcpy(m.distance,"12.4 mi");strcpy(m.elapsed,"42 min");
  front(g,t,m,0);save("tools");
  using namespace deckdraw;
  prepare(0,true);rmui::header(g,t,"All tools","Letter to open");
  Tile tiles[15]; const char*names[]={"DRIVE","WARDRV","WIFI/BT","WATCH","FOX","RF MON","SPECTRUM","AIRTIME","RADAR","MECP","FIELD","SD CARD","MOTION","BURROW","MORE"};
  const char*stat[]={"12.4 mi","83 stops","412 wifi","18 seen","find a signal","-74 dBm","915 MHz","12%","38 nearby","2 devices","GPS on","1.2 GB","wifi sensing","4210 best","what's new"};
  uint8_t icons[]={IC_DRIVE,IC_WARDRIVE,IC_WIFI,IC_FLOCK,IC_FOX,IC_RF,IC_SPECTRUM,IC_AIR,IC_RADAR,IC_MECP,IC_FIELD,IC_SD,IC_MOTION,IC_GAME,IC_MORE};
  for(int i=0;i<15;i++)setTile(tiles[i],names[i],stat[i],icons[i],i==3,"dwbfxrsaneicmgo"[i]);
  rmui::toolsGrid(g,t,tiles,15,2,.7f);
  save("grid");
}
static void profile(){
  tooldraw::WarrenModel m;m.level=7;m.xpInto=245;m.xpNext=500;m.badgeGot=8;m.badgeTotal=22;m.mood=2;
  m.nHead=4;strcpy(m.head[0],"412 networks");strcpy(m.head[1],"3 cameras");strcpy(m.head[2],"14 trackers");strcpy(m.head[3],"12.4 mi driven");
  for(int j=0;j<3;j++){
    prepare(0,true);rmui::header(g,t,"RabbitMesh",j?"Left / right":"Show companion");
    m.tab=j;m.nRows=j==1?6:3;
    const char* badges[]={"First hop","On the air","Explorer","Night shift","Scout","Pathfinder"};
    const char* detail[]={"Send a message","Meet 5 nodes","Drive 10 miles","After midnight","Find 100 networks","Drive 50 miles"};
    const char* quests[]={"Easy - 5 messages","Med - 10 miles","Hard - 100 networks"};
    for(int i=0;i<m.nRows;i++){
      auto&r=m.rows[i];r.got=i<(j==1?3:1);
      strcpy(r.name,j==1?badges[i]:quests[i]);strcpy(r.sub,j==1?detail[i]:i==0?"5 / 5":i==1?"7 / 10":"26 / 100");
      strcpy(r.right,i==0?"+10 XP":i==1?"+25 XP":"+50 XP");r.pct=i==0?100:i==1?70:26;
    }
    strcpy(m.foot,"new quests each day");rmui::stats(g,t,m,1200);
    save(!j?"stats":j==1?"badges":"quests");
  }
}
static void people(){
  prepare(0,true);
  rmui::header(g,t,"Contacts","38/38  type to find");
  rmui::filters(g,t,45,"All","Recent",-1);
  const char*names[]={"Scout","Relay North","Jetty","Blue Harbor","Lightship"};
  const char*route[]={"direct   0.4 mi","2 hops   6.2 mi","1 hop   1.7 mi","direct","3 hops   20 mi"};
  const char*ago[]={"now","1m","8m","17m","1h"};
  for(int k=0;k<5;k++)rmui::contact(g,t,70+34*k,34,k==0,names[k],k==1?2:1,route[k],ago[k],!k);
  save("contacts");
}
static void settings(){
  prepare(0,true);rmui::header(g,t,"Settings","1/18");
  const char* labels[]={"Profile","Radio & Mesh","Channels","Contacts","Bluetooth","Wi-Fi"};
  const char* sub[]={"Field unit","910.525","4","","linked","off"};
  for(int i=0;i<6;i++)rmui::setting(g,t,i,8+155*(i%2),46+i/2*58,149,52,labels[i],sub[i],i==0);
  rmui::settingsFoot(g,t,0,18);
  save("settings");
  prepare(0,true);rmui::header(g,t,"Display",keypad?"1/11":"1/13");
  const char* labels1[]={"brightness","night brightness","night from","night until","dim after","screen off after","keyboard light"};
  const char* values1[]={"12 / 16","4 / 16","21:00","06:00","30 s","90 s","50%"};
  const char* labels2[]={"brightness","dim after","screen off after","keyboard light","lock face after screen off","unlock with center or round keys","wake screen on message"};
  const char* values2[]={"12 / 16","30 s","90 s","50%","","",""};
  for(int i=0;i<7;i++)
    rmui::menuRow(g,t,42+i*28,28,keypad && i>3?rmui::Toggle:rmui::Adjust,
                  keypad?labels2[i]:labels1[i],keypad?values2[i]:values1[i],i==0,i!=6);
  save("display");
}
// A find's page, as test/finds_test.cpp gets it from the real Watch: every line has to fit its row.
static void findPage(const char* name,const char* title,const std::vector<std::array<const char*,3>>& rows){
  prepare(0,true);rmui::header(g,t,title,"");
  int i=0,bad=0;
  for(auto& r:rows){
    const rmui::Row k=r[0][0]=='#'?rmui::Section:r[0][0]=='i'?rmui::Info:r[0][0]=='>'?rmui::Submenu:rmui::Action;
    const int f=k==rmui::Info?rmtools::Text:rmtools::Tag;
    if((k==rmui::Info||k==rmui::Submenu) && length(f,r[1])+length(f,r[2])+12>(k==rmui::Info?287:273)){
      fprintf(stderr,"too long: %s / %s\n",r[1],r[2]);bad++;
    }
    rmui::menuRow(g,t,42+i++*28,28,k,r[1],r[2],false,false,false,title);
  }
  assert(!bad);
  save(name);
}
static void findPages(){
  findPage("find-camera","Possible camera",{{"a","walk it down (fox hunt)",""},{"i","heard","Flock camera signature"},{"i","sure?","strong: what cameras send"},
    {"i","signal","-71 dBm  ch 6  2 s ago"},{"#","is it really one?",""},{">","what is it?","not said yet"},{"i","heard here before","3 days: it stays here"}});
  findPage("find-weak","Possible camera",{{"i","heard","Liteon radio, as in laptops"},{"i","sure?","weak: mostly not cameras"},{"i","heard here before","3 days, as home gear is"},
    {"i","heard here before","1 day: come by another day"},{"i","heard here before","needs gps and the clock"},{"i","heard here before","no: it moves about"},{"i","heard here before","can't tell: it changes"}});
  findPage("whats-new","What's new",{{"#","cameras, sensors, tags, drones",""},{"a","watch: what's around you",""},{">","cameras heard","2"},{">","sound sensors heard","0"},
    {">","drones heard","1"},{">","what you've checked","3"},{"i","open a camera for","what is it? / heard here"}});
  findPage("whats-new2","What's new",{{"#","mesh",""},{">","Meshtastic","off"},{">","antenna test","A against B"},{">","roll call","everyone OK?"},
    {"a","carrot hogs: who used the air",""},{"#","fun",""},{"a","the burrow: games, rain, tunes",""}});
  findPage("find-ask","Can you see it?",{{"#","say only what you can see",""},{"a","yes, it's a camera",""},{"a","it's a sound sensor",""},{"a","not a camera",""}});
  findPage("find-drone","drone",{{"i","serial","TEST0SERIAL0001"},{"i","aircraft","quad, in the air"},{"i","drone at","346 m N, 2 s ago"},{"i","height","60 m above the ground"},
    {"i","going","28 mph SW"},{"i","pilot at","223 m NW"},{"i","is it true?","its own word: can be faked"}});
}
// Compile the actual LockView. Only the hardware and sample data below are stubs.
#include <ctime>
#include "Arduino.h"
struct Canvas:LGFX{
  void setClipRect(int,int,int,int){}
  void clearClipRect(){}
  void scroll(int,int y){assert(y<=0 && y>=-120);std::move(px.begin()-320*y,px.end(),px.begin());}
};
struct TouchEvent{enum Code{Drag,Tap,Swipe,Up,Down}; Code type;int x,y,x0,y0,dx=0,dy=0;char dir=0;};
namespace L{constexpr int W=320,H=240,BODY_Y=42,ROW_H=BOARD_ROW_H;}
#include "view.inc"
static uint32_t nowMs;
uint32_t millis(){return nowMs;}
struct MockNav {
  Theme& theme(){return t;}
  bool notification=false,popped=false;
  void pop(){popped=true;}
  void dismissToast(){notification=false;}
  bool toastUp(){return notification;}
  void toast(const char*){notification=true;}
} nav;
static bool g_node=true;
struct Settings {bool squatchQuiet=false,wheelUnlock=true;} ui_settings;
struct Dimmer {bool dark=false;bool asleep(){return dark;}bool dimmed(){return false;}} dimmer;
namespace app{
  uint16_t n=0;
  bool left=false,valid=true;
  bool pluggedIn(){return false;}
  int batteryPct(){return 87;}
  uint16_t unread(){return n;}
  bool radioOk(){return g_node;}
  int lockSignalSize(){return 1;}
  bool lockSignalLeft(){return left;}
  bool timeValid(){return valid;}
  uint32_t epoch=1798364460u;
  uint32_t now(){return epoch;}
  void applyTheme(){}
}
namespace regional{int offset=0;int offsetMin(uint32_t){return offset;}}
const char* quipNext(){return "One hop at a time.";}
const char* clockText(uint32_t){return "09:41";}
const char* dateText(uint32_t){return "Sun, Dec 27";}
void drawStatusBar(Canvas& d,const Theme&,bool=true,bool=true){
  std::copy(systemBar.begin(),systemBar.end(),d.px.begin());
}
void drawLockSignal(Canvas& d,const Theme& th){
  for(int i=0;i<4;i++){
    int x=(app::left?8:286)+i*7;
    if(i<3)d.fillRect(x,39-i*5,5,6+i*5,th.green);
    else d.drawRect(x,39-i*5,5,6+i*5,th.greenDim);
  }
}
#include "talk.inc"
#include "lock.inc"

namespace transition {
constexpr int W=320,H=240;
int g_rowLo=0,g_rowHi=240;
#include "strip.inc"
const Theme& T(){return t;}
struct Strip{uint16_t*out;int y0,y1;};
static std::string prefix;
static uint32_t step;
uint32_t tnow(){return step*20;}
bool testStop(uint32_t){assert(step<20);return false;}
bool stopped(){return false;}
void pushFull(Canvas&c){assert(g.px==c.px);}
const uint16_t*bufOf(Canvas&c){return c.px.data();}
template<class F>void frameStrips(int y,int end,F fn){
  assert(y==0 && end==H);
  for(int j=0;j<H;j+=16){
    g_rowLo=j;g_rowHi=j+16;
    Strip band{g.px.data(),j,j+16};fn(band);
  }
  if(step>0 && step<12){
    // Only the edge colors are in panel byte order. The mock's frame pixels are native.
    auto orig=g.px;
    const int edge=(int)(easeInOut(step/12.f)*(H+6))-3;
    for(int k=0;k<2;k++){
      int row=(prefix=="open")?239-edge-k:edge+k;
      if(row>=0 && row<240)for(int x=0;x<W;x++)g.px[row*W+x]=sw(g.px[row*W+x]);
    }
    save(prefix+std::to_string(100+step),false);g.px=orig;
  }
  ++step;
}
#include "reveal.inc"
void run(Canvas& a,Canvas& b,bool up){
  step=0;prefix=up?"open":"close";reveal(a,b,up,240);
  assert(step==13 && g.px==b.px);
}
}
static void lockAction(){
  Canvas screen,home;
  messages(true);home.px=g.px;
  prepare(0,false,0,true);
  nowMs=2200;
  LockView view;
  ui_settings.squatchQuiet=true;view.tick();ui_settings.squatchQuiet=false;
  for(int i=0;i<60;i++){
    nowMs=4200+i*100;
    if(i==11){
      if(keypad)view.key('u');
      else view.touch({TouchEvent::Tap,160,90,160,90});
      assert(!nav.popped && !nav.notification);
    }
    view.tick();view.draw(screen);
    g.px=screen.px;
    save("play"+std::to_string(100+i));
  }
  transition::run(screen,home,true);
  transition::run(home,screen,false);
  assert(view.isLock());
  if(keypad)view.press();
  else{
    view.touch({TouchEvent::Drag,60,145,62,170});view.draw(screen);
    view.touch({TouchEvent::Up,60,145,62,170});assert(!nav.popped);
    view.touch({TouchEvent::Swipe,60,108,62,170});
  }
  assert(nav.popped);nav.popped=false;
  for(int id=0;id<9;id++){
    app::n=99;app::left=(id%2);g_node=false;app::valid=id!=1;
    holidaycore::birthdayToday()=true;
    prepare(id,false,app::n,true);
    LockView sample;
    for(int k=0;k<36;k++){
      nowMs+=100;
      if(k==2 || k==8 || k==14){
        if(keypad)sample.key('x');
        else sample.touch({TouchEvent::Tap,161,118,161,118});
      }
      sample.tick();sample.draw(screen);
      assert(std::equal(systemBar.begin(),systemBar.end(),screen.px.begin()));
    }
    assert(!nav.popped);
    ui_settings.squatchQuiet=true;sample.tick();sample.draw(screen);ui_settings.squatchQuiet=false;
  }
  ui_settings.wheelUnlock=false;
  view.key('a');assert(nav.popped);nav.popped=false;
  holidaycore::birthdayToday()=false;
  app::valid=g_node=ui_settings.wheelUnlock=true;
  app::n=0;app::left=false;
  dimmer.dark=true;view.dirty=false;view.tick();assert(!view.dirty);dimmer.dark=false;
  puts("LockView, poke, quiet, birthday, dim sleep, unlock and both strip transitions passed.");
}
#include "render_flow.inc"
#include "handheld_review.inc"
// Discover nearby, the progress page and the SOS countdown, in every theme.
static void pages(){
  const char* names[]={"Hilltop RPT","Ghent Repeater","a1b2c3 (new)","Larchmont North Tower","Dock 12","Oak \xF0\x9F\x8C\xB3 Ridge","Pier"};
  for(int id=0;id<9;id++){
    const std::string n=std::to_string(id);
    auto head=[&](const char*r){prepare(id,true);rmui::header(g,t,"Discover nearby",r);rmpage::discoverScope(g,t,60,140,54,id%2?-1:.7f);};
    head("Listening 7s");
    for(int i=0;i<7;i++){
      rmpage::Answer a{names[i],9.f-4*i,6.f-3.5f*i,60+(int)(cosf(i*1.7f)*(12+5*i)),140+(int)(sinf(i*1.7f)*(12+5*i)),i==6?300u:9000u,i==1};
      rmpage::discoverBlip(g,a);rmpage::discoverRow(g,t,60+22*i,a);
    }
    rmpage::discoverHead(g,t,7);rmpage::discoverFoot(g,t);save("discover-"+n);
    head(keypad?"R: again":"Tap: again");rmpage::discoverNone(g,t,id%2);save("discover-none-"+n);
    prepare(id,true);rmpage::progress(g,t,"downloading update",id*400000u,3204357);save("progress-"+n,false);
    prepare(id,true);g.fillRect(0,18,320,222,rmpage::SOS_RED);rmpage::sos(g,7,"#hrmesh");save("sos-"+n);
  }
}
int main(int argc,char**argv){
  assert(argc==2);dir=argv[1];assert(rmface::hit(160,120) && !rmface::hit(160,215) && !rmface::hit(85,120));
  for(int i=0;i<9;i++){
    locked(i,1300);save("scene"+std::to_string(i));
    messages(true,i);save("home"+std::to_string(i));
  }
  locked(0,2200,"Boop received.");save("talk");
  locked(0,1500,"Happy birthday!",22,0,true);save("birthday");
  locked(0,1100);save("lock");
  messages(true);save("home");messages(false);save("messages");
  settings();findPages();tools();profile();people();
  prepare(0,false);
  warrencompanion::State s={7,245,500,14,2,"09:41","Sun, Dec 27",{warrencompanion::kIdle,0}};
  warrencompanion::draw(g,t,s,false);rmui::companionNav(g,t);save("companion");
  prepare(0,false);rmstart::goodbye(g,t,1220,380);save("off",false);
  lockAction();
  pages();
  checkFlow();
  review::checkHandheld();
  printf("%s system surfaces passed\n",keypad?"M9":"T-Deck");
}
