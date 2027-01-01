// Device-free input and raster checks. See handheld_extract.py for the production code under test.
namespace review {
using std::max;
using std::min;
using String=std::string;
using hostlist::RowKind;
using hostlist::MenuRow;
using hostlist::drawHeader;
using hostlist::drawScrollbar;
struct MenuView : hostlist::MenuView {
  explicit MenuView(const char* title){_title=title;}
  void adjust(const char* title,std::function<String()> read,std::function<void(int)> fn){
    _rows.push_back({RowKind::Adjust,title,read,{},{},fn});
  }
  void toggle(const char* title,std::function<bool()> read,std::function<void()> fn){
    _rows.push_back({RowKind::Toggle,title,{},read,fn,{}});
  }
  void action(const char*title,std::function<void()> fn){
    _rows.push_back({RowKind::Action,title,{},{},fn,{}});
  }
};
static MenuView *s_quickView=nullptr;
static int opened=-1,returns=0,hints=0,settingsOpened=0,saves=0;
struct Navigation {
  Theme& theme(){return t;}
  void toast(const char*,int=0){++hints;}
  void push(MenuView* m){assert(s_quickView==m);}
  void pop(){++returns;}
  void statusChanged(){}
} nav;
static const char* const subs[]={"Field unit","910.525","4","","linked","off","searching","UTC -05:00",
    "","","","on","","","","","", ""};
struct DemoTile {
  const char*label;
  int id;
  void open()const{opened=id;}
  String sub()const{
    if(id==9) return THEMES[6+t.scene-SCENE_NEONRABBIT].name;
    if(id==15)return "87%";
    return subs[id];
  }
};
struct Options {
  bool wifiOn=false,ble=true,gpsOn=true,sound=true;
  int volume=60;
} ui_settings;
struct {void setFull(int){}} dimmer;
struct {bool fresh(){return false;}} gps;
void markUiDirty(){++saves;}
void previewSound(int){}
void gpsPower(bool){}
bool bleEnabled(){return ui_settings.ble;}
bool bleConnected(){return ui_settings.ble;}
void bleSetEnabled(bool){}
namespace wifi {
  bool enabled(){return ui_settings.wifiOn;}
  bool connected(){return false;}
  void setEnabled(bool,bool){}
}
namespace power {
  static bool on=false;
  bool saver(){return on;}
  void setSaver(bool x){on=x;}
}
bool saverBlocks(){return power::saver();}
namespace app {
  static unsigned light=12;
  int brightnessNow(){return light;}
  void setBrightnessNow(uint8_t n){light=n;}
  bool nightNow(){return false;}
  struct Spec{int msg=0;};
  Spec themeSpec(){return {};}
  void openSettings(){++settingsOpened;}
  void applySound(){}
}
#if !BOARD_HAS_TOUCH
static void keyQuickSettings(bool);
#endif
static bool s_on=false;
struct {bool wirelessUsed=false;} s_last;
static drivecore::Slice s_found;
static char s_skipped[80]="";
static int shows=0,details=0;
void start(){s_on=true;}
void stop(){s_on=false;}
void showSummary(){++shows;}
namespace wifidrive {
  static int count=0;
  static uint32_t run=7;
  const int* sessionFinds(){return count?&count:nullptr;}
  uint32_t runId(){return run;}
}
namespace finds {
  void open(const int*p,const char*,uint32_t from,uint32_t to){assert(p && *p && to>from);++details;}
}
namespace flockhunt {int mappedCount(){return 1;}void updateMap(){}}
struct ResultFixture:View {
  std::vector<uint16_t> _lists[3];
  int _list=0,_sel=0,_first=0,_reading=0,last=-1;
  String _err;
  struct F {int f[20];} src;
  F *_src=&src;
  ResultFixture(){for(int i=0;i<12;i++){src.f[i]=i;_lists[0].push_back(i);}}
  void detail(int i){last=i;}
  void draw(Canvas&)override{}
};
using namespace wdcore;
static constexpr int BODY_Y=42;
static size_t s_reviewN=83;
static Stop s_review[4000]={};
static uint8_t s_dir=DIR_LINK;
static const char s_reviewName[]="2026-12-27_0941.csv";
static constexpr int REVIEW_MAX=4000;
static String db(int8_t x){
  char a[24];snprintf(a,sizeof a,"%.1f",x/4.f);return x==-128?"--":a;
}
static int maps=0;
static void showReview(){++maps;}
#include "handheld.inc"
static void testTools(){
  Tools tools;
  for(int i=0;i<T_COUNT;i++){
    tools._focus=i;tools.roll(1,0);assert(tools._focus==(i%3==2?i:i+1));
    tools._focus=i;tools.roll(-1,0);assert(tools._focus==(i%3==0?i:i-1));
    tools._focus=i;tools.roll(0,1);assert(tools._focus==(i>=12?i:i+3));
    tools._focus=i;tools.roll(0,-1);assert(tools._focus==(i<3?i:i-3));
    tools._focus=i;tools.key('\n');assert(tools.launched==i);
    tools._focus=-1;tools.key(TILE_KEY[i]);assert(tools.launched==i&&tools._focus==i);
#if BOARD_HAS_TOUCH
    const int x=4+105*(i%3),y=46+38*(i/3);
    tools.launched=-1;
    assert(tools.touch({TouchEvent::Tap,x+20,y+22,0,0})&&tools.launched==i);
    assert(!tools.touch({TouchEvent::Tap,x+101,y+22,0,0}));
    assert(!tools.touch({TouchEvent::Tap,x+24,y+34,0,0}));
#endif
  }
  s_review[0].link4=34;
  RunReviewView review(110,95,22);
#if BOARD_HAS_TOUCH
  assert(!review.touch({TouchEvent::Tap,35,98,0,0})&&maps==0);
  assert(review.touch({TouchEvent::Tap,45,215,0,0})&&maps==1);
#else
  review.press();assert(maps==1);
#endif
}

static TouchEvent tap(int x,int y){return {TouchEvent::Tap,x,y,x,y};}
static void testBounds(){
  int hit[18]={};
  for(int y=0;y<240;y++)for(int x=0;x<320;x++){
    for(int first=0;first<=6;first++){
      const int which=rmui::settingsHit(x,y,first,0,18);
      int expected=-1;
      for(int i=0;i<6;i++){
        const int a=8+155*(i%2),b=46+58*(i/2);
        if(x>=a&&x<a+149&&y>=b&&y<b+52)expected=2*first+i;
      }
      assert(which==expected);
      if(which>=0)hit[which]++;
    }
    int tool=-1;
    if(!keypad)for(int k=0;k<15;k++){
      int tx=4+105*(k%3),ty=46+38*(k/3);
      if(x>=tx&&x<tx+101&&y>=ty&&y<ty+34)tool=k;
    }
    assert(rmui::toolHit(x,y,15)==tool);
    assert(rmui::stepAt(x)==(x>=162&&x<190?-1:x>=286&&x<314?1:0));
    assert(rmtools::tripHit(x,y)==(!keypad&&y>=210&&y<238&&x>=5&&x<315));
    int tab=-1;
    if(!keypad&&y>=42&&y<70)for(int i=0;i<3;i++)if(x>=4+i*106&&x<104+i*106)tab=i;
    assert(rmtools::tabHit(x,y)==tab);
    int row=!keypad&&x>=5&&x<315&&y>=84&&y<224?(y-84)/28:-1;
    assert(rmtools::rowHit(x,y)==row);
#if BOARD_HAS_TOUCH
    int tile=-1;
    for(int i=0;i<6;i++){
      int a=8+i%3*104,b=134+i/3*54;
      if(x>=a&&x<a+96&&y>=b&&y<b+48)tile=i;
    }
    assert(QuickPanel::tileAt(x,y)==tile);
    assert(QuickPanel::sliderAt(x,y)==(x<38||x>=310?-1:y>=61&&y<85?0:y>=103&&y<127?1:-1));
#endif
  }
  for(int n:hit)assert(n>=149*52);
  // Slow drags may end with a row slightly offset. Ignore slivers at either end.
  for(int off=-57;off<=57;off++)for(int y=0;y<240;y++){
    int left=-1;
    for(int k=-1;k<=3;k++){
      const int start=46+off+58*k;
      if(start>=42&&start+52<=218&&y>=start&&y<start+52)left=2*(3+k);
    }
    assert(rmui::settingsHit(82,y,3,off,18)==left);
    assert(rmui::settingsHit(180,y,3,off,18)==(left<0?-1:left+1));
  }
}
static void testSettings(){
  g_node=true;
  SettingsGrid grid;
#if BOARD_HAS_TOUCH
  assert(!grid.touch(tap(7,60))&&!grid.touch(tap(158,65))&&!grid.touch(tap(35,101)));
  assert(grid.touch(tap(205,70))&&opened==1);
  opened=-1;
  grid.press();assert(opened==-1);
  grid.press();assert(opened==1);
  grid.touch({TouchEvent::Drag,0,0,0,0,0,-31});
  assert(!grid.touch(tap(11,50)));
  assert(grid.touch(tap(35,83))&&opened==2);
  grid.touch({TouchEvent::Drag,0,0,0,0,0,-620});
  assert(grid.touch(tap(255,190))&&opened==17);
  assert(!grid.touch(tap(187,226)));
  grid=SettingsGrid();grid.roll(0,0);
#endif
  for(int pass=0;pass<2;pass++){
    g_node=pass==0;
    for(int i=0;i<18;i++){
      opened=-1;
      grid.press();
      bool needs=i<5||i==13||i==14;
      assert(opened==(!g_node&&needs?-1:i));
      grid.rotate(1);
    }
  }
  g_node=true;
  grid.roll(1,0);grid.roll(0,1);grid.press();assert(opened==3);
  grid.roll(1,0);grid.press();assert(opened==3);
  grid.key('b');grid.key('\n');assert(opened==4);
}
static void testMenu(){
  int number=5,toggles=0;
  MenuView menu("Display");
  menu.adjust("value",[&]{return std::to_string(number);},[&](int d){number+=d;});
  menu.toggle("test",[]{return false;},[&]{toggles++;});
#if BOARD_HAS_TOUCH
  assert(!menu.touch(tap(25,57))&&!menu.touch(tap(222,57)));
  assert(!menu.touch(tap(285,65))&&!menu.touch(tap(316,65))&&number==5);
  assert(menu.touch(tap(162,57))&&number==4);
  assert(menu.touch(tap(313,57))&&number==5);
  menu.press();assert(menu._wheel&&!menu._editing);
#endif
  assert(menu.roll(1,0)&&number==6);
  menu.key('\n');assert(menu._editing);
  assert(menu.roll(-1,0)&&number==5);
  menu.rotate(-1);assert(number==6);
  assert(menu.backspace()&&!menu._editing);
  menu.rotate(1);menu.press();assert(toggles==1);
#if BOARD_HAS_TOUCH
  menu.rotate(-1);menu.press();assert(menu._editing);
  menu.touch({TouchEvent::Drag,160,36,160,51,0,-15});
  assert(!menu._wheel&&!menu._editing);
#endif
}
static void testQuick(){
  settingsOpened=0;
#if BOARD_HAS_TOUCH
  QuickPanel panel;
  panel.touch(tap(296,56));assert(app::light==12);
  panel.touch(tap(46,74));assert(app::light==1);
  panel.touch(tap(302,74));assert(app::light==16);
  panel.touch(tap(246,95));assert(ui_settings.volume==60);
  ui_settings.sound=false;
  const int old=saves;
  panel.touch({TouchEvent::Down,46,116,46,116});
  panel.touch({TouchEvent::Drag,174,116,46,116});
  assert(saves==old);
  panel.touch({TouchEvent::Up,174,116,46,116});
  assert(ui_settings.sound&&ui_settings.volume==50&&saves==old+1);
  panel.touch(tap(108,146));assert(!ui_settings.wifiOn);
  panel.touch(tap(270,209));assert(settingsOpened==1);
  panel.roll(0,1);panel.roll(0,1);panel.roll(0,1);panel.roll(1,0);
  assert(panel._focus==3);
  panel.press();assert(!ui_settings.ble);
#else
  SettingsGrid grid;grid.key('Q');
  assert(s_quickView&&s_quickView->_rows.size()==8);
  MenuView& m=*s_quickView;
  assert(m.roll(-1,0)&&app::light==11);
  m.rotate(1);ui_settings.sound=false;
  assert(m.roll(1,0)&&ui_settings.volume==65&&ui_settings.sound);
  m.rotate(1);m.press();assert(ui_settings.wifiOn);
  const int popped=returns;
  m.rotate(5);hostlist::render(m);m.press();assert(settingsOpened==0&&returns==popped+1);
  delete s_quickView;s_quickView=nullptr;
  Dashboard home; home.key('q');
  assert(s_quickView&&s_quickView->_rows.size()==8);
  s_quickView->_focus=7;s_quickView->_scroll=1;
  s_quickView->press();assert(settingsOpened==1);
  delete s_quickView;s_quickView=nullptr;
#endif
  ui_settings=Options();app::light=12;
}
static void testDrive(){
  DriveView run;SummaryView end;
  int prev=shows;
#if BOARD_HAS_TOUCH
  assert(!run.touch(tap(56,209))&&!s_on);
  assert(run.touch(tap(44,222))&&s_on);
  assert(!run.touch({TouchEvent::Drag,21,224,11,224})&&s_on);
  assert(run.touch(tap(314,237))&&!s_on);
#else
  run.press();assert(s_on);run.press();assert(!s_on);
#endif
  assert(shows==prev+1);
  for(int used=0;used<2;used++)for(int count=0;count<2;count++){
    s_last.wirelessUsed=used;wifidrive::count=count;s_found.begin(7,3);s_found.feed(7,3+count);
    const int before=details,backs=returns;
    assert(reviewAvailable()==bool(used&&count));
#if BOARD_HAS_TOUCH
    assert(!end.touch(tap(4,211)));
    assert(end.touch(tap(6,210)));
#else
    end.press();
#endif
    assert(details==before+int(used&&count)&&returns==backs+int(!(used&&count)));
  }
  // another wardrive since: its finds aren't the drive's, nor are ones from before it
  assert(reviewAvailable());wifidrive::run=8;assert(!reviewAvailable());wifidrive::run=7;
  s_found.begin(7,4);assert(!reviewAvailable());s_found.feed(7,5);assert(reviewAvailable());
  s_on=true;assert(!reviewAvailable());s_on=false;
  ResultView list;
#if BOARD_HAS_TOUCH
  assert(!list.touch(tap(106,53))&&!list.touch(tap(130,229)));
  assert(list.touch(tap(127,55))&&list._list==1);
  assert(!list.touch(tap(35,94)));
  assert(list.touch(tap(8,55))&&list._list==0);
  assert(list.touch(tap(73,223))&&list._sel==4&&list.last==-1);
  assert(list.touch(tap(73,223))&&list.last==4);
  list._reading=true;assert(!list.touch(tap(14,90)));list._reading=false;
#endif
  list.key('w');list.roll(0,9);assert(list._sel==9&&list._first==5);
  list.press();assert(list.last==9);
  list.roll(1,0);assert(list._list==1&&list._sel==0&&list._first==0);
  list.key('b');assert(list._list==2);list.roll(1,0);assert(list._list==0);
}
static void samples(int id){
  const auto pre="ux"+std::to_string(id)+"-";
  auto show=[&](auto& view,const char*name){
    prepare(id,true);
    hostlist::render(view);
    save(pre+name);
  };
  RunReviewView saved(110,95,22);
  show(saved,"saved-run");
  s_on=true;s_reviewN=REVIEW_MAX;
  RunReviewView large(5232,3684,620);show(large,"capped");
  s_on=false;s_reviewN=83;
  MenuView menu("Wardrive");
  menu._rows.push_back({RowKind::Info,"needs",[]{return "GPS ready    SD ready";}});
  menu._rows.push_back({RowKind::Info,"status",[]{return "running  83 stops";}});
  menu._rows.push_back({RowKind::Value,"start / stop survey",[]{return "stop";}});
  menu.action("live view + nodes",[]{});menu.action("show coverage on map",[]{});
  menu.action("review a run",[]{});menu._rows.push_back({RowKind::Header,"survey"});
  show(menu,"survey-on");
  prepare(id,true);Front f;
  f.level=7;f.into=45;f.cost=100;f.tick=18;f.driving=f.listening=f.surveying=true;
  f.radioOn=f.wifiOn=true;f.wifi=412;f.watch=18;f.bt=96;f.stops=83;f.answered=61;f.frequency=910.525f;f.load=12;
  strcpy(f.distance,"12.4 mi");strcpy(f.elapsed,"42m 08s");
  front(g,t,f,3);save(pre+"active");
  SettingsGrid grid;
  if(!keypad)grid.roll(0,0);
  show(grid,"settings");
  grid.rotate(10);show(grid,"middle");
  grid.rotate(7);show(grid,"bottom");
  g_node=false;SettingsGrid offline;show(offline,"offline");g_node=true;
#if BOARD_HAS_TOUCH
  QuickPanel panel;show(panel,"quick");
#else
  keyQuickSettings(false);show(*s_quickView,"quick");
  s_quickView->rotate(7);show(*s_quickView,"quick-more");
  delete s_quickView;s_quickView=nullptr;
#endif
  MenuView themes("Theme");
  for(int index:THEME_ORDER){
    assert(rmui::paletteRow(g,Ink(t),42,THEMES[index].name,"",Ink(t).card,false));
    themes._rows.push_back({RowKind::Value,THEMES[index].name,[id,index]()->String{
      if(index==id+6)return id<3?"active":"showing now";
      return index==6&&id>=3?"yours":"";
    }});
  }
  themes._rows.push_back({RowKind::Toggle,"holiday themes by date",{},[]{return true;}});
  themes._rows.push_back({RowKind::Value,"my birthday",[]{return "Dec 27";}});
  themes._wheel=true;
  themes._focus=2;show(themes,"themes");themes._focus=10;show(themes,"calendar");
  using tooldraw::DriveModel;
  DriveModel drive;drive.illustration=rmui::tripArt;
  auto showTrip=[&](const char*name){
    prepare(id,true);tooldraw::drive(g,t,drive);save(pre+name);
  };
  drive.needsMet=false;
  strcpy(drive.needs,"SD card missing, waiting for GPS");
  showTrip("limited");
  drive.page=DriveModel::DRIVING;
  strcpy(drive.time,"1m 12s");strcpy(drive.dist,"0.0 mi");strcpy(drive.moving,"0s");
  strcpy(drive.skipped,"Trip and mesh survey");drive.following=2;
  showTrip("warning");
  drive.page=DriveModel::SUMMARY;drive.following=0;
  showTrip("no-results");
  drive.nFiles=1;strcpy(drive.files[0],"track  2026-12-27_0941.gpx");showTrip("route-only");
}
static void checkHandheld(){
  prepare(0,true);
  testBounds();testTools();testSettings();testMenu();testQuick();
  for(int id=0;id<9;id++){prepare(id,true);testDrive();samples(id);}
  puts("Handheld controls, hit regions, review availability, selections and nine theme sets passed.");
}
} // namespace review
