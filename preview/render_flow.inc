// Desktop-only. Exercise the production holiday service with a tiny in-memory NVS adapter.
#include <set>
#include "holiday.h"
static uint8_t storedMonth,storedDay;
static bool autoDates=true;
static uint32_t dismissed=0;
struct Preferences {
  bool begin(const char*k,bool){return !strcmp(k,"rm-hol");}
  void end(){}
  bool getBool(const char*,bool){return autoDates;}
  void putBool(const char*,bool v){autoDates=v;}
  uint32_t getUInt(const char*,uint32_t){return dismissed;}
  void putUInt(const char*,uint32_t v){dismissed=v;}
  uint8_t getUChar(const char*k,uint8_t){return !strcmp(k,"bm")?storedMonth:storedDay;}
  void putUChar(const char*k,uint8_t v){(!strcmp(k,"bm")?storedMonth:storedDay)=v;}
};
#include "holiday.inc"
static void checkDates(){
  using namespace holidaycore;
  using namespace warrencompanion;
  app::valid=true;app::epoch=1798157700u; // 25 Dec 2026, 00:15 UTC
  regional::offset=-300;
  auto advanceClock=[](){nowMs+=31000;holiday::tick();};
  advanceClock();assert(!birthdayToday());
  uint8_t m,d;
  assert(!birthdayParse("13-04",m,d) && !birthdayParse("04-31",m,d));
  assert(birthdayParse("12-25",m,d));
  holiday::setBirthday(m,d);
  assert(!birthdayToday() && storedMonth==12 && storedDay==25);
  holiday::s_loaded=false;holiday::s_bm=0;holiday::s_bd=0;
  holiday::birthday(m,d);assert(m==12 && d==25);
  app::epoch+=18000;advanceClock();
  assert(birthdayToday() && holiday::shownId()==11);
  Player player;assert(player.update(5,birthdayToday(),nowMs).kind==kBirthday);
  assert(player.update(5,birthdayToday(),nowMs+8000).kind==kSceneShow);
  holiday::setAuto(false);advanceClock();assert(birthdayToday() && holiday::shownId()==-1);
  app::valid=false;holiday::tick();assert(!birthdayToday());
  app::valid=true;holiday::tick();assert(birthdayToday());
  app::epoch+=86400;advanceClock();assert(!birthdayToday());
  app::epoch-=86400;advanceClock();assert(birthdayToday());
  assert(birthdayParse("",m,d));holiday::setBirthday(m,d);
  assert(!birthdayToday() && !storedMonth && !storedDay);
  assert(birthdayParse("02-29",m,d));
  assert(birthdayOn(m,d,2026,2,28) && !birthdayOn(m,d,2028,2,28) && birthdayOn(m,d,2028,2,29));
  regional::offset=0;holiday::setAuto(true);app::epoch=1798364460u;advanceClock();
  const int dates[][2]={{10,31},{11,26},{12,25},{12,31},{4,5},{7,4}};
  for(int i=0;i<6;i++){
    struct tm local={};
    local.tm_year=126;local.tm_mon=dates[i][0]-1;local.tm_mday=dates[i][1];local.tm_hour=12;
    app::epoch=uint32_t(timegm(&local));advanceClock();
    assert(holiday::shownId()==9+i && !birthdayToday());
    holiday::setBirthday(dates[i][0],dates[i][1]);
    Player show;
    assert(show.update(i+3,birthdayToday(),nowMs).kind==kBirthday);
    // Optional export uses the same player as the companion, with a real saved date
    // and the holiday selected by the calendar. No simulated taps or manual triggers.
    if(i==2 && getenv("RM_MOTION_FRAMES")){
      for(unsigned frame=0;frame<140;frame++){
        const auto event=show.update(i+3,birthdayToday(),nowMs+frame*100);
        assert(event.kind==(frame<80?kBirthday:kSceneShow));
        prepare(holiday::shownId()-6,false);
        warrencompanion::State pose={7,245,500,frame,1,"12:00","Fri, Dec 25",event};
        warrencompanion::draw(g,t,pose,false);
        rmui::companionNav(g,t);
        save("calendar"+std::to_string(100+frame));
      }
    }
    assert(show.update(i+3,birthdayToday(),nowMs+8000).kind==kSceneShow);
    holiday::setBirthday(0,0);assert(!birthdayToday());
  }
  app::epoch=1798364460u;advanceClock();
  puts("Saved date, reload, local rollover, invalid clock, clearing, leap day and six overlapping holidays passed.");
}
#include <functional>
namespace hostlist {
using String=std::string;
using std::max;
#include "rows.inc"
struct MenuView {
  void draw(Canvas&);
  bool dirty=false;
  void rotate(int);
  bool roll(int,int);
  bool touch(const TouchEvent&);
  void key(char);
  bool backspace();
  void press();
#include "menufields.inc"
struct TextPageView {
  String _title;
  std::vector<String> _lines;
  int _scroll=0,_dragAcc=0;
  void draw(Canvas&);
};
static void drawHeader(Canvas&c,const char*title,const char*right=""){rmui::header(c,t,title,right);}
static void sanitize(const char*s,char*dst,size_t n){strlcpy(dst,s,n);}
static void drawRich(Canvas&c,const char*s,int x,int y){c.drawString(s,x,y);}
#include "lists.inc"
#include "controls.inc"
template<class V> void render(V& view){
  Canvas c;c.px=g.px;view.draw(c);g.px=c.px;
}
}

static void menuPreview(int id,int page){
  const bool wifi=page==1;
  prepare(id,true);
  using namespace hostlist;
  MenuView menu;
  menu._title=page==2?"Review a run":wifi?"WiFi + BT wardrive":"Wardrive";
  const char* meshRows[]={"needs","status","start / stop survey","live view + nodes","show coverage on map","review a run","survey"};
  const char* wifiRows[]={"needs","status","start / stop","live view","follow one (with the direction arrow)","what was found (this log)","scan"};
  for(int i=0;i<7;i++){
    if(page==2){
      char label[52];snprintf(label,sizeof label,"2026-12-%02d    %02d%02d.csv",27-i,i+9,15+i);
      menu._rows.push_back({RowKind::Action,label});
    }else{
      auto kind=i<2?RowKind::Info:i==2?RowKind::Value:i==6?RowKind::Header:RowKind::Action;
      menu._rows.push_back({kind,(wifi?wifiRows:meshRows)[i],
                    [i](){return i==0?"GPS ready    SD ready":i==1?"stopped":i==2?"start":"";}});
    }
  }
  hostlist::render(menu);
  if(!BOARD_HAS_TOUCH && page<2)assert(menu._focus==2);
}
static void driveFlow(int id){
  using namespace tooldraw;
  const std::string prefix="ui"+std::to_string(id)+"-";
  for(int i=0;i<3;i++){
    menuPreview(id,i);save(prefix+(i==0?"wardrive":i==1?"wireless":"review"));
  }
  prepare(id,true);
  hostlist::TextPageView review={"Review",{"run   2026-12-27_0941.csv","stops 83   answered 61   dead 22",
      "rows  83   answers 61","","#Saved run","","press: show it on the map"}};
  hostlist::render(review);save(prefix+"review-detail");
  prepare(id,true);
  hostlist::TextPageView detail={"WiFi network",{"Harbor Guest","lock  Open","#Sample record"}};
  hostlist::render(detail);save(prefix+"detail");
  prepare(id,true);
  hostlist::TextPageView empty={"Review",{}};
  hostlist::render(empty);
  assert(!rmui::pageLine(g,t,46,0,"Caf\xc3\xa9",true));
  assert(!rmui::pageLine(g,t,64,1,"A long continuous string with many characters that must retain its original width.",true));
  DriveModel d;d.illustration=rmui::tripArt;
  d.camMap=true;
  strcpy(d.last,"8.2 mi in 23m 10s, 39 mesh stops");
  auto paint=[&](const char*k){
    prepare(id,true);
    rmui::header(g,t,"Drive","");
    tooldraw::drive(g,t,d);
    assert(g.px[120*320+9]==Ink(t).card);
    assert(g.px[212*320+22]!=Ink(t).bg);
    save(prefix+k);
  };
  paint("start");
  d.page=DriveModel::DRIVING;
  strcpy(d.time,"42m 08s");strcpy(d.moving,"37m 20s");strcpy(d.dist,"12.4 mi");
  d.meshOn=d.wifiOn=true;d.stops=83;d.answered=61;d.newRep=2;
  d.wifi=412;d.open=37;d.bt=96;d.cams=3;
  strcpy(d.watch,"2 cameras, 14 trackers, 1 drone");
  paint("live");
  d.page=DriveModel::SUMMARY;
  strcpy(d.files[0],"track  2026-12-27_0941.gpx");strcpy(d.files[1],"mesh   2026-12-27_0941.csv");
  strcpy(d.files[2],"wigle  2026-12-27_0941_wifi.csv");strcpy(d.files[3],"watch  2026-12-27_0941_watch.csv");
  strcpy(d.files[4],"#press: see them");d.nFiles=5;
  d.canReview=true;paint("summary");
  d.nFiles=0;d.stops=d.answered=d.newRep=0;strcpy(d.needs,"SD card missing");
  d.following=1;paint("nosave");
  MeshWdModel wm;wm.on=wm.fix=true;
  strcpy(wm.time,"42m 08s");strcpy(wm.gps,"GPS ready");strcpy(wm.file,"2026-12-27_0941.csv");
  strcpy(wm.probe,"Last stop   3 answers");strcpy(wm.colour,"Coverage");
  strcpy(wm.newName,"Harbor Relay");wm.probes=83;wm.answered=61;wm.dead=22;wm.newFound=2;
  prepare(id,true);tooldraw::meshWd(g,t,wm);save(prefix+"mesh");
  WifiBtModel w;w.on=w.fix=true;
  strcpy(w.time,"42m 08s");strcpy(w.gps,"GPS ready");strcpy(w.file,"2026-12-27_0941_wifi.csv");
  w.wifiN=412;w.openN=37;w.bleN=96;w.wifiNow=9;w.bleNow=3;w.rows=508;
  const char* names[]={"Harbor Guest","Studio 04","Blue Lantern","Pier Cafe","Beacon Hill"};
  const char* devices[]={"Pocket radio","Fitness band","Headphones","Smart lamp","Travel speaker"};
  w.nRecent=4;
  for(int i=0;i<4;i++){
    auto&r=w.recent[i];r.kind=i==0?1:i==2?2:0;
    strcpy(r.name,i==2?devices[i]:names[i]);strcpy(r.sub,i==0?"Open":i==2?"Bluetooth":"WiFi");
    r.rssi=-53-i*7;
  }
  prepare(id,true);tooldraw::wifiBt(g,t,w);save(prefix+"wireless-live");
  FindsModel f;
  f.count[0]=412;f.count[1]=37;f.count[2]=96;
  static_assert(FINDS_ROW_Y==84 && FINDS_ROW_H==28 && FINDS_ROWS==5,"Check list bounds");
  for(int tab=0;tab<4;tab++){
    f.list=tab%3;f.sel=tab==3?-1:1;f.nRows=tab==3?0:5;
    strcpy(f.status,tab==3?"Reading file":"2026-12-27_0941_wifi.csv");
    strcpy(f.empty,"Waiting for results");
    if(tab==3)memset(f.count,0,sizeof f.count);
    snprintf(f.pos,sizeof f.pos,"%d/%u",f.sel+1,(unsigned)f.count[f.list]);
    for(int i=0;i<f.nRows;i++){
      auto&r=f.rows[i];r.ble=tab==2;r.open=tab==1||(!tab && i==0);
      strcpy(r.name,r.ble?devices[i]:names[i]);
      strcpy(r.sub,r.ble?"Bluetooth":r.open?"Open":"Protected");
      r.rssi=-53-i*7;r.weak=i==4;
    }
    prepare(id,true);
    rmui::header(g,t,tab?"Found: wifi + bt":"Found on the drive","");
    auto head=g.px;
    tooldraw::finds(g,t,f);
    assert(std::equal(head.begin(),head.begin()+42*320,g.px.begin()));
    if(f.nRows)assert(g.px[(FINDS_ROW_Y+FINDS_ROW_H+5)*320+5]==Ink(t).accent);
    save(prefix+(tab==0?"list":tab==1?"open":tab==2?"bt":"empty"));
  }
}
// Compare only scenery. Never count the clock, signal, rabbit, controls, or text.
static std::vector<uint16_t> cropMotion(int panel){
  std::vector<uint16_t> out;
  auto crop=[&](int x,int y,int w,int h){
    for(int v=y;v<y+h;v++){
      auto a=g.px.begin()+320*v+x;out.insert(out.end(),a,a+w);
    }
  };
  if(panel<2){
    crop(13,89,71,78);crop(229,89,72,78);crop(220,51,64,37);
  } else if(panel==2){
    crop(254,19,63,12);crop(254,49,63,11);
  }else crop(217,20,60,66);
  assert(std::equal(systemBar.begin(),systemBar.end(),g.px.begin()));
  return out;
}
static void checkFlow(){
  checkDates();
  for(int id=0;id<9;id++){
    driveFlow(id);
    prepare(id,true);rmui::header(g,t,"Theme","");
    for(int n=0;n<5;n++)rmui::menuRow(g,t,42+n*28,28,rmui::ValueRow,THEMES[THEME_ORDER[n+4]].name,THEME_ORDER[n+4]==id+6?"active":"",false,false,false,"Theme");
    rmui::menuRow(g,t,182,28,rmui::Toggle,"holiday themes by date","",false,true);
    rmui::menuRow(g,t,210,28,rmui::ValueRow,"my birthday","Dec 27",true);
    save("dates"+std::to_string(id));
    std::set<std::vector<uint16_t>> frames[4];
    std::vector<uint16_t> footer;
    for(unsigned k=0;k<40;k++){
      locked(id,100*k);
      frames[0].insert(cropMotion(0));
      if(k==0)footer.assign(g.px.begin()+218*320,g.px.end());
      else assert(std::equal(footer.begin(),footer.end(),g.px.begin()+218*320));
      if(getenv("RM_MOTION_FRAMES"))save("motion"+std::to_string(id)+"-"+std::to_string(100+k));
      prepare(id,false);
      warrencompanion::State s={7,245,500,k,1,"09:41","Sun, Dec 27",{warrencompanion::kIdle,0}};
      warrencompanion::draw(g,t,s,false);rmui::companionNav(g,t);
      frames[1].insert(cropMotion(1));
      messages(true,id,k*250);frames[2].insert(cropMotion(2));
      prepare(id,true);Front tools;tools.tick=k;tools.level=7;tools.into=45;
      tools.cost=100;front(g,t,tools,0);frames[3].insert(cropMotion(3));
      if(k==13)save("deck"+std::to_string(id));
    }
    printf("Theme %d distinct side crops / 40 (lock, companion, home, tools)  %zu %zu %zu %zu\n",
           id+1,frames[0].size(),frames[1].size(),frames[2].size(),frames[3].size());
    fflush(stdout);
    for(auto& f:frames)assert(f.size()>=4);
  }
}
