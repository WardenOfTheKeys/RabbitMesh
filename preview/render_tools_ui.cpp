// Host-only examples. No demo telemetry is included in the firmware.
#include "themes.h"
#include "deck_front.h"
#include "tool_draw.h"
#include "direction_draw.h"
#include <cassert>
#include <fstream>
#include <iostream>
using namespace rmtools;
static LGFX display;
static Theme theme;
static std::string folder;
static std::vector<uint16_t> systemRows;
static void prepare(int id=0){
  assert(id>=0 && id<9);
  const auto&t=THEMES[id+6];
  theme.apply(display,t.palette,t.style); theme.scene=t.scene;
  auto&g=display; Ink p(theme);
  std::fill(g.px.begin(),g.px.end(),p.bg);
  type(g,6,5,142,Tag,"RabbitMesh",p.accent,p.bg);
  type(g,188,5,32,Tag,"9:41",white,p.bg);
  bars(g,231,3,-48,p.accent,p.bg);
  type(g,251,5,34,Tag,"87%",fog,p.bg,Right);
  g.drawRect(291,4,21,10,white);g.fillRect(312,7,2,4,white);g.fillRect(293,6,15,6,mint);
  g.drawFastHLine(0,17,320,p.line);
  systemRows.assign(g.px.begin(),g.px.begin()+320*18);
}
static void save(std::string name){
  assert(std::equal(systemRows.begin(),systemRows.end(),display.px.begin()));
  std::ofstream f(folder+"/"+name+".ppm",std::ios::binary);
  assert(f);
  f<<"P6\n320 240\n255\n";
  for(uint16_t p:display.px){
    f.put(char((p>>11)*255/31)); f.put(char(((p>>5)&63)*255/63)); f.put(char((p&31)*255/31));
  }
}
static Front example(){
  Front m;
  m.level=7;m.into=265;m.cost=400;m.tick=2;
  m.driving=true;strcpy(m.distance,"12.4 mi");strcpy(m.elapsed,"42m 08s");
  m.listening=true;m.watch=18;m.flags=1;
  m.wifiOn=true;m.wifi=412;m.bt=96;m.stops=83;m.answered=61;m.surveying=true;
  m.radioOn=true;m.frequency=910.525f;m.load=12;
  return m;
}
static void home(){
  const Front m=example();
  for(int i=0;i<9;i++){
    prepare(i);front(display,theme,m,0);save("theme-"+std::to_string(i));
  }
  prepare();front(display,theme,m,0);save("home");
  prepare();front(display,theme,Front{},Library);save("empty");
  if(keypad){
    int col=0;
    assert(hit(5,95)==Miss);
    for(int i=0;i<3;i++){
      assert(movePad(i,0,-1,col)==Warren && col==i);
      assert(movePad(Warren,0,1,col)==i);
      assert(movePad(i+3,0,1,col)==Library && col==i);
      assert(movePad(Library,0,-1,col)==i+3);
    }
    for(int i:{0,1,2,3,4,5,int(Warren),int(Library)}){
      prepare();front(display,theme,m,i);save("focus-"+std::to_string(i));
    }
    return;
  }
  for(int row=0;row<2;row++)for(int col=0;col<3;col++){
    int x=5+col*105,y=95+row*73;
    for(int a: {0,50,99})for(int b: {0,34,66})assert(hit(x+a,y+b)==row*3+col);
    assert(hit(x+100,y)==Miss && hit(x,y+67)==Miss);
  }
  assert(hit(10,17)==Miss && hit(10,18)==Return && hit(164,47)==Warren && hit(310,50)==Library);
  assert(moved(2,0,-1)==Library && moved(Library,0,1)==2 && moved(1,0,1)==4);
}
static void pages();
static void instruments();
int main(int argc,char**argv){
  if(argc!=2)return 1;
  folder=argv[1];home();pages();instruments();std::cerr<<"Tools preview checks passed\n";
}

static void pages(){
  auto&g=display;
  tooldraw::DriveModel d;
  d.camMap=true;
  strcpy(d.last,"8.2 mi in 23m10s, 39 mesh stops");
  prepare();tooldraw::drive(g,theme,d);save("drive-idle");
  d.page=tooldraw::DriveModel::DRIVING;
  strcpy(d.dist,"12.4 mi"); strcpy(d.time,"42m08s");strcpy(d.moving,"37m20s");
  d.meshOn=d.wifiOn=true; d.stops=83;d.answered=61;d.newRep=2;d.wifi=412;d.open=37;d.bt=96;d.cams=3;
  strcpy(d.watch,"2 cameras, 14 trackers, 1 drone");
  prepare();tooldraw::drive(g,theme,d);save("drive");
  tooldraw::WatchModel w;
  w.n[1]=2;w.n[7]=1;w.n[2]=14;w.n[4]=1;w.n[5]=1;w.following=1;w.nRows=4;
  w.live=true;strcpy(w.source,"Listening");
  const char* types[]={"AirTag","Possible gunshot sensor","Possible Axon gear","Drone"};
  const char* info[]={"Unknown tracker","Raven","Axon","Remote ID"};
  int groups[]={2,7,1,5};
  for(int j=0;j<4;j++){
    auto&r=w.rows[j];strcpy(r.kind,types[j]);strcpy(r.sub,info[j]);
    r.group=groups[j];r.agoS=3+j*7;r.follow=j==0;r.rssi=-50-9*j;
  }
  prepare();tooldraw::watchLive(g,theme,w);save("watch");
  tooldraw::WifiBtModel b;
  b.on=true;b.wifiNow=14;b.wifiN=412;b.bleN=96;b.bleNow=11;b.openN=37;b.nRecent=4;
  strcpy(b.time,"12m03s");strcpy(b.gps,"NO GPS FIX");strcpy(b.file,"drive-1227.csv");
  b.nNotes=1;strcpy(b.notes[0],"Waiting for GPS to start logging");
  const char* names[]={"CoffeeShop-Guest","Headphones","Library-WiFi","Kitchen speaker"};
  const char* detail[]={"WPA2","Bluetooth","Open","Bluetooth"};
  for(int j=0;j<4;j++){
    auto&r=b.recent[j];strcpy(r.name,names[j]);strcpy(r.sub,detail[j]);
    r.kind=j%2?2:j==2?1:0;r.rssi=-52-12*j;
  }
  prepare();tooldraw::wifiBt(g,theme,b);save("wifi-no-gps");
  b.fix=true;b.nNotes=0;b.rows=1342;strcpy(b.gps,"GPS 9 sats");
  prepare();tooldraw::wifiBt(g,theme,b);save("wifi");
  tooldraw::MeshWdModel mesh;
  mesh.on=mesh.fix=true;mesh.probes=83;mesh.answered=61;mesh.dead=22;mesh.newFound=2;
  strcpy(mesh.newName,"Bay Link");strcpy(mesh.time,"42m08s");strcpy(mesh.gps,"GPS 9 sats");
  strcpy(mesh.probe,"Last stop, 3 replies");strcpy(mesh.colour,"Both ways");strcpy(mesh.file,"trip-1227.csv");
  mesh.nNodes=3;
  const char* stations[]={"Bay Link","Harbor","Old Town"};
  for(int i=0;i<3;i++){
    auto&r=mesh.nodes[i];strcpy(r.name,stations[i]);
    r.hasUs=r.hasWe=true;r.hearsUs=8-5.5f*i;r.weHear=6-6.f*i;r.link=r.weHear;r.seen=24-8*i;
  }
  prepare();tooldraw::meshWd(g,theme,mesh);save("mesh");
  deckdraw::MonitorModel rf{};
  deckcore::Series<96> samples,noise;
  for(int i=0;i<64;i++){
    samples.push(int16_t(-91+9*sinf(.35f*i)+6*sinf(1.25f*i)+4*cosf(2.95f*i)));
    noise.push(int16_t(-120+1.6f*cosf(.5f*i)));
  }
  rf.rssiS=&samples;rf.noiseS=&noise;rf.heard=true;rf.rssi=samples.at(63);rf.noise=noise.at(63);
  rf.perMin=18;rf.marginDb=8.5f;rf.nRows=4;
  strcpy(rf.radio,"910.525 MHz  SF7  BW62.5");
  strcpy(rf.rows[0].text,"1s  Message   direct    1 hop");
  strcpy(rf.rows[1].text,"4s  Status    direct    0 hops");
  strcpy(rf.rows[2].text,"8s  Message   direct    28 B");rf.rows[2].tx=true;
  strcpy(rf.rows[3].text,"13s  Beacon   flood    2 hops");
  prepare();radioPage(g,theme,rf,"Pick row    L log");save("radio");
  tooldraw::FoxModel f;
  f.mode=0;f.have=f.fresh=true;strcpy(f.target,"Mesh signal");
  f.avg=-64;f.last=-63;f.peak=-58;f.level=.68f;f.peakLevel=.8f;f.trend=1;f.agoS=1;
  prepare();int slot=tooldraw::fox(g,theme,f);assert(slot==166);
  // On hardware, the unmodified controller paints the native direction slot.
  // This host-only illustration reserves that same space.
  mark(g,11,slot+10,Pin,blue,theme.bg);
  type(g,35,slot+4,268,Tag,"GPS",blue,theme.bg);
  type(g,35,slot+19,268,Text,"Waiting for a position fix",fog,theme.bg);
  save("fox");
  // Stress the compact states and check that none redraw the status row.
  w.nRows=9;w.sel=8;
  for(int i=4;i<w.nRows;i++){w.rows[i]=w.rows[2];snprintf(w.rows[i].sub,40,"Device with a long name %d",i);}
  w.rows[8].mine=true;strcpy(w.rows[8].kind,"Long device name");
  prepare();tooldraw::watchLive(g,theme,w);save("watch-scrolled");
  for(int n=1;n<=9;n++)for(int i=0;i<n;i++)for(int v:{4,5}){
    int s=watchStart(i,n,v);
    assert(s>=0 && s<=i && i<s+v);
  }
  b.nNotes=3; b.fix=false;b.fileOk=false;strcpy(b.file,"No SD card");strcpy(b.gps,"NO GPS FIX");
  strcpy(b.notes[1],"Bluetooth paused");strcpy(b.notes[2],"#No log file");
  strcpy(b.recent[0].name,"A-very-very-long-name-for-testing");
  b.wifiN=UINT32_MAX;b.bleOn=false;
  prepare();tooldraw::wifiBt(g,theme,b);save("wifi-stress");
  d.needsMet=false;strcpy(d.needs,"No GPS fix");strcpy(d.skipped,"No SD card");
  d.following=3;d.meshOn=d.wifiOn=false;strcpy(d.dist,"1280.1 km");
  prepare();tooldraw::drive(g,theme,d);save("drive-stress");
  f.have=f.fresh=false;strcpy(f.wait,"Waiting for a reading");strcpy(f.target,"Mesh signal");
  prepare();assert(tooldraw::fox(g,theme,f)==166);save("fox-wait");
  for(int id=0;id<9;id++){
    auto checked=[](){assert(std::equal(systemRows.begin(),systemRows.end(),display.px.begin()));};
    prepare(id);tooldraw::watchLive(g,theme,w);checked();
    prepare(id);tooldraw::drive(g,theme,d);checked();
    prepare(id);tooldraw::wifiBt(g,theme,b);checked();
    prepare(id);tooldraw::fox(g,theme,f);checked();
    prepare(id);tooldraw::meshWd(g,theme,mesh);checked();
    prepare(id);radioPage(g,theme,rf,"Press for details");checked();
    Front m=example();
    m.name="LONG RABBIT NAME";m.flags=65535;m.watch=m.stops=m.wifi=UINT32_MAX;
    m.answered=UINT32_MAX;m.level=99;m.cost=5000;m.into=1234;
    for(int j=0;j<9;j++){if(keypad && j==Return)continue;m.tick=45+j;front(g,theme,m,j);checked();}
  }
  if(std::getenv("RM_ANIMATE")){
    auto a=example();
    for(int j=0;j<49;j++){
      const int tour[]={0,1,2,5,4,3,Library,3,0,Warren,0};
      a.tick=j;prepare();front(g,theme,a,keypad?tour[j/5]:0);
      char stem[22];snprintf(stem,sizeof stem,"anim-%02d",j);save(stem);
    }
  }
}

// The instruments and safety pages (deck_scopes.h), in every state they have. "all" draws each
// one in all nine themes: nothing may spill onto the status bar or out of its touch rows.
static void walk(foxcore::Gradient& gr,uint32_t& now){                 // an L-shaped walk, louder to the north-east
  now=1000;
  for(int i=0;i<40;i++,now+=1000){
    const double e=i<20?i*2.0:40,n=i<20?0:(i-20)*2.0;
    gr.add(36.85+n/111320.0,-76.28+e/(111320.0*cos(36.85*M_PI/180)),-80+.2f*(e+n),now);
  }
}
static void instruments(){
  auto&g=display;
  auto every=[&](const char*name,auto draw){
    for(int id=0;id<9;id++){prepare(id);draw();save(id?std::string(name)+"-t"+std::to_string(id):std::string(name));}
  };
  // skimmer check
  tooldraw::SkimModel s;s.secs=9;strcpy(s.dev,keypad?"ThinkNode M9":"T-Deck");
  every("skim-listen",[&]{tooldraw::skimmer(g,theme,s);});
  s.secs=41;every("skim-clear",[&]{tooldraw::skimmer(g,theme,s);});
  s.n=6;for(int i=0;i<6;i++){s.rows[i].rssi=-52-7*i;s.rows[i].close=i<1?2:i<3?1:0;snprintf(s.rows[i].name,28,i?"A long serial module name %d":"HC-05",i);}
  every("skim-here",[&]{tooldraw::skimmer(g,theme,s);});
  s.sel=5;s.rows[0].close=1;prepare();tooldraw::skimmer(g,theme,s);save("skim-near");s.sel=0;s.rows[0].close=0;
  s=tooldraw::SkimModel{};s.listening=false;prepare();tooldraw::skimmer(g,theme,s);save("skim-off");
  s=tooldraw::SkimModel{};s.listening=false;strcpy(s.why,"the wardrive isn't scanning bluetooth");prepare();tooldraw::skimmer(g,theme,s);save("skim-wardrive");
  s=tooldraw::SkimModel{};s.secs=41;s.n=1;s.rows[0].rssi=-50;s.rows[0].close=1;s.rows[0].weak=true;strcpy(s.rows[0].name,"unnamed serial radio");prepare();tooldraw::skimmer(g,theme,s);save("skim-gadget");
  // flock cameras
  tooldraw::FlockModel f;strcpy(f.near1,"no camera map: menu > update camera map");
  prepare();assert(tooldraw::flock(g,theme,f)==-1);save("cams-off");
  f.listening=f.wifi=true;f.ch=6;prepare();assert(tooldraw::flock(g,theme,f)==-1);save("cams-wait");
  f.heard=23;f.camLike=2;f.target=true;strcpy(f.what,"Flock camera signature");f.level=2;
  strcpy(f.mac,"xx:xx:xx:4f:a1:07");f.dbm=-71;f.agoS=2;f.strength=.58f;f.vLevel=2;f.mapped=1204;
  strcpy(f.verdict,"heard 40 m from a mapped camera: it fits");strcpy(f.near1,"nearest 0.3 km NE: Flock Safety");
  strcpy(f.near2,"faces SW   Town of Example Police");
  foxcore::Gradient gr;foxcore::SmoothBearing sm;uint32_t now=0;walk(gr,now);
  every("cams",[&]{int y=tooldraw::flock(g,theme,f);assert(y==110);g.setFont(&fonts::Font2);
    dirdraw::draw(g,theme,10,y,312,gr,sm,true,true,now);});
  f.level=0;f.vLevel=0;f.wifi=true;strcpy(f.what,"Silicon Labs radio, as in gadgets");strcpy(f.verdict,"a mapped camera is 140 m off: could be it");
  every("cams-weak",[&]{tooldraw::flock(g,theme,f);});
  f.level=1;f.vLevel=1;f.ble=true;f.wifi=false;strcpy(f.what,"possible Flock battery pack");strcpy(f.verdict,"not on the map: look, then add it to OSM");
  foxcore::Gradient none;foxcore::SmoothBearing sn;
  prepare();dirdraw::draw(g,theme,10,tooldraw::flock(g,theme,f),312,none,sn,false,true,now,7,21);save("cams-nogps");
  // the pointer under the fox hunt's meter
  tooldraw::FoxModel x;x.mode=2;strcpy(x.target,"CoffeeShop-Guest  ch 6");strcpy(x.pos,"2/9  </>");x.have=x.fresh=true;
  x.avg=-64;x.last=-62;x.peak=-58;x.level=.62f;x.peakLevel=.71f;x.trend=1;x.agoS=1;
  every("fox-way",[&]{int y=tooldraw::fox(g,theme,x);dirdraw::draw(g,theme,8,y,320,gr,sm,true,true,now);});
  // what Watch sends it to: a camera it listens for, a drone with its own word, a tag that changed its address
  strcpy(x.target,"Flock camera signature a107  ch 6");x.pos[0]=0;prepare();tooldraw::fox(g,theme,x);save("fox-camera");
  x.have=x.fresh=false;strcpy(x.wait,"listening for it");strcpy(x.note,"listening on every channel for it");x.noteWarn=true;prepare();tooldraw::fox(g,theme,x);save("fox-looking");
  x.have=x.fresh=true;x.noteWarn=false;strcpy(x.target,"TEST0SERIAL0001 0405  ch 6");strcpy(x.note,"it says: 346 m N, 60 m up");prepare();tooldraw::fox(g,theme,x);save("fox-drone");
  x.mode=3;strcpy(x.target,"AirTag 0003");strcpy(x.note,"new address: likely the same one");prepare();tooldraw::fox(g,theme,x);save("fox-tag");
  // motion
  tooldraw::MotionModel m;using MM=tooldraw::MotionModel;
  strcpy(m.via,"home-net");m.fps=19.6f;m.rssi=-47;m.phase=.9f;
  m.state=MM::LEARNING;m.learned=.4f;m.learnLeftS=18;prepare();tooldraw::motion(g,theme,m);save("motion-learn");
  for(int i=0;i<60;i++)m.hist[i]=.25f+.1f*sinf(i*1.7f)+((i>20&&i<31)?1.1f+.4f*sinf(i):0);
  m.state=MM::STILL;m.level=.3f;m.events=2;m.haveLast=true;m.lastAgoS=29;every("motion-still",[&]{tooldraw::motion(g,theme,m);});
  for(int i=50;i<60;i++)m.hist[i]=1.3f+.5f*sinf(i*.9f);
  m.state=MM::MOTION;m.level=1.6f;m.events=3;m.lastAgoS=0;every("motion-moving",[&]{tooldraw::motion(g,theme,m);});
  m.state=MM::NO_SIGNAL;strcpy(m.warn,"the router isn't answering");prepare();tooldraw::motion(g,theme,m);save("motion-nosignal");
  m=MM{};strcpy(m.warn,"stop the WiFi/BT wardrive first");prepare();tooldraw::motion(g,theme,m);save("motion-off");
  // airtime
  deckcore::Airtime air;
  for(int k=0;k<600;k+=10){air.add(1000+k,250+200*sinf(k*.02f)+(k*7919%300),false);if(k%40==0)air.add(1000+k,70,true);}
  deckdraw::AirModel am;am.a=&air;am.nowS=1600;am.load1=air.loadPct(1600,6);am.load10=air.loadPct(1600,59);am.peak=air.peakPct();
  am.txPct10=.12f;strcpy(am.radio,"20 B = 41 ms on air");
  every("air",[&]{airPage(g,theme,am);});
  am.duty=10;am.load1=34;prepare();airPage(g,theme,am);save("air-duty");
  deckcore::Airtime quiet;am=deckdraw::AirModel{};am.a=&quiet;prepare();airPage(g,theme,am);save("air-quiet");
  // radar
  deckdraw::Blip bl[8]={};
  const char*nm[]={"Hilltop RPT","Ocean View Rm","WardenBase","Ghent Repeater","Larchmont","NorfolkSensor","Dock 12","CBBT Relay"};
  const uint8_t ty[]={2,3,1,2,1,4,1,2};
  const double di[]={420,900,1150,1600,2300,3100,4200,9000},br[]={40,300,170,95,220,10,130,60};
  for(int i=0;i<8;i++){strcpy(bl[i].name,nm[i]);bl[i].type=ty[i];bl[i].dist=di[i];bl[i].brg=br[i];
    bl[i].eastM=di[i]*sin(br[i]*M_PI/180);bl[i].northM=di[i]*cos(br[i]*M_PI/180);}
  deckdraw::RadarModel r;r.b=bl;r.n=8;r.sel=1;r.rangeM=deckcore::radarRange(2300,true);r.haveMe=true;r.sweep=1.2f;
  every("radar",[&]{radarPage(g,theme,r);});
  r=deckdraw::RadarModel{};prepare();radarPage(g,theme,r);save("radar-empty");
  // spectrum
  static speccore::Sweep sw;sw.reset();
  deckdraw::SpecModel sp;sp.s=&sw;sp.meshMHz=910.525f;sp.span=speccore::makeSpan(910.525f,24);
  for(int q=0;q<speccore::WF_ROWS+4;q++)for(int i=0;i<speccore::BINS;i++){
    const float mhz=sp.span.freq(i);int v=-120+int((i*7919+q*104729)%5);
    if(fabsf(mhz-910.525f)<.1f&&(q%5==1||q%7==3))v=-84+(q%3)*4;
    if(fabsf(mhz-915.f)<.08f)v=-76;
    if(mhz>902.2f&&mhz<903.6f&&q%9<4)v=-100+(i%3);
    sw.put(sw.pos,v);sw.next();
  }
  sp.cursor=sp.span.bin(915.f);sp.owns=true;every("spectrum",[&]{spectrumPage(g,theme,sp);});
  sp.cursor=speccore::BINS-1;sp.owns=false;sp.frozen=true;prepare();spectrumPage(g,theme,sp);save("spectrum-held");
  sp=deckdraw::SpecModel{};sp.s=&sw;prepare();spectrumPage(g,theme,sp);save("spectrum-none");
  // MECP
  deckdraw::MecpItem it[4]={};
  const char*raw[]={"MECP/0/M01 S01 P05 3pax 36.8500,-76.2800 trail washed out","MECP/1/T01 T04 36.9101,-76.1922","MECP/3/L07 L15","MECP/1/M01 M02 M03 T01 T04 S01 S02 L07 12pax 36.8500,-76.2800 bridge is out, take the north road and bring rope, water and blankets"};
  const char*from[]={"Hilltop in #hrmesh","Ghent RPT in #757","you in #hrmesh","A long sender name here in #a-long-channel"};
  const char*age[]={"2m","41m","3h","12d"};
  for(int i=0;i<4;i++){mecpcore::Decoded d;mecpcore::decode(raw[i],d);it[i].sev=d.sev;strcpy(it[i].words,d.words);
    snprintf(it[i].from,sizeof it[i].from,"%s",from[i]);strcpy(it[i].age,age[i]);it[i].hasPos=d.hasPos;}
  deckdraw::MecpModel me;me.items=it;me.n=4;every("mecp",[&]{mecpPage(g,theme,me);});
  me.sel=3;me.first=1;assert(length(Text,it[3].words)>540);prepare();mecpPage(g,theme,me);save("mecp-last");
  me=deckdraw::MecpModel{};prepare();mecpPage(g,theme,me);save("mecp-empty");
}
