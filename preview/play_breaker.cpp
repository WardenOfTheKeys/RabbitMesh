// Mock peripherals. Use the actual BricksView, input dispatch and RGB565 draw calls.
#include <cassert>
#include <functional>
#include <string>
#include <cstdio>
#include <cmath>
#include <set>
#include "Arduino.h"
#include "themes.h"
#include "bricks.h"
#include "bricks_arcade.h"
#include "touch.h"
using Canvas=LGFX;
static uint32_t nowMs=0;
uint32_t millis(){return nowMs;}
uint32_t esp_random(){return 12345;}
#include "view.inc"
namespace L { constexpr int W=320, HEAD_Y=18,HEAD_H=24; }
static int s_badgeX0=265,s_badgeX1=280;
namespace app {
  static int settings=0,unread=0;
  void openUnread(){unread++;}
  void openQuickSettings(){settings++;}
}
struct Nav {
  Theme t;
  View* active=nullptr;
  int _depth=2,pops=0;
  bool banner=false,_barTouch=false,_barEat=false,_bannerTouch=false;
  unsigned _afterUnlockAt=0,_bannerUntil=0,_bannerAt=0;
  std::function<void()> _bannerTap,_afterUnlock;
  Theme& theme(){return t;}
  View* top(){return active;}
  bool onBanner(int,int){return banner;}
  bool touch(const TouchEvent&);
  void push(View*v){active=v;}
  void pop(){pops++;}
  void toast(const char*,unsigned=0){}
  void invalidate(){}
} nav;
#include "touch.inc"
struct { bool dark=false;bool asleep(){return dark;} } dimmer;
struct { int count=0;void playSmall(const Jingle*){count++;} } jingle;
static bool noMemory=false;
enum {MALLOC_CAP_SPIRAM=1,MALLOC_CAP_8BIT=2};
void* heap_caps_malloc(size_t bytes,int){assert(bytes==153600);return noMemory?nullptr:malloc(bytes);}
void heap_caps_free(void*p){free(p);}
struct Preferences {
  inline static uint32_t best=4210;
  inline static bool sound=true;
  bool begin(const char*store,bool){assert(!strcmp(store,"rm-game"));return true;}
  uint32_t getULong(const char*k,int){assert(!strcmp(k,"best"));return best;}
  bool getBool(const char*k,bool){assert(!strcmp(k,"sound"));return sound;}
  void putULong(const char*,uint32_t v){best=v;}
  void putBool(const char*,bool v){sound=v;}
  void end(){}
};
#include "controller.inc"
using namespace bricks;
static Canvas screen;
static void theme(int i){
  nav.t.apply(screen,THEMES[i+6].palette,THEMES[i+6].style);
  nav.t.scene=THEMES[i+6].scene;
}
static void writeFrame(const std::string& stem){
  assert(screen.px.size()==320*240 && textOps().empty());
  FILE*f=fopen((stem+".ppm").c_str(),"wb");assert(f);
  fprintf(f,"P6\n320 240\n255\n");
  std::vector<unsigned char> out;out.reserve(320*240*3);
  for(uint16_t c:screen.px){
    out.push_back((c>>11)*255/31);out.push_back(((c>>5)&63)*255/63);out.push_back((c&31)*255/31);
  }
  assert(fwrite(out.data(),1,out.size(),f)==out.size());assert(!fclose(f));
}
static void advance(BricksView&v,int ms){nowMs+=ms;v.tick();}
static void touch(TouchEvent::Type type,int x,int y){
  TouchEvent e{};e.type=type;e.x0=e.x=x;e.y0=e.y=y;
  nav.touch(e);
}
static void tap(int x,int y){touch(TouchEvent::Down,x,y);touch(TouchEvent::Tap,x,y);}
static void inputs(){
  theme(0);const bool keys=rmtools::keypad;
  {
    BricksView view;nav.active=&view;
    assert(view.fullScreen() && !view.headerBack() && !view.swipeBack());
    assert(view.wantsAllKeys() && !view.coasts() && view._show.cover);
    if(keys)view.press();else tap(82,173);
    assert(!view._show.cover && view._g.state==SERVE);
    if(keys)view.roll(1,0);else touch(TouchEvent::Drag,178,210);
    advance(view,40);
    assert(view._g.px==178 && view._g.ball[0].x==178);
    view.roll(0,-1);
    assert(view._g.aim==12);
    if(keys)view.key('\n');else tap(43,27);
    assert(view._g.state==PLAY && nav.pops==0);
    assert(fabsf(view._g.ball[0].vx-150*sinf(view._g.launchRadians()))<.01f);
    view._g.take(D_WIDE);view._g.take(D_SLOW);advance(view,64);
    if(keys)view.press();else tap(298,12);
    assert(view._g.state==PAUSED && !app::settings && !app::unread);
    view.draw(screen);auto before=screen.px;
    float prev=view._g.target,wide=view._g.wideS,slow=view._g.slowS;
    view.roll(-8,0);view.key('a');advance(view,8000);view.draw(screen);
    assert(screen.px==before && view._g.target==prev && view._g.wideS==wide && view._g.slowS==slow);
    if(keys)view.press();else tap(170,174);
    assert(view._g.state==PLAY && view._g.target==prev);
    view.key('p');assert(view._g.state==PAUSED);view.key('P');assert(view._g.state==PLAY);
    view.key('s');assert(!Preferences::sound);view.key('S');assert(Preferences::sound);
    dimmer.dark=true;advance(view,2000);dimmer.dark=false;assert(view._g.state==PAUSED);
    view.press();view.resume();assert(view._g.state==PAUSED);view.press();
    if(!keys){
      int n=0;nav.banner=true;nav._bannerTap=[&](){n++;};tap(301,12);
      assert(n==1 && view._g.state==PLAY);nav.banner=false;
      tap(301,10);assert(view._g.state==PAUSED);view.press();
    }
    view._g.lives=1;view._g.score=7777;view._g.ball[0].y=244;advance(view,16);
    assert(view._g.state==OVER && view._show.record && Preferences::best==7777);
    view.press();assert(view._g.lives==3 && !view._g.score && view._g.state==SERVE);
    view.press();view._g.score=7777;view._g.lives=1;view._g.ball[0].y=244;advance(view,16);
    assert(view._g.state==OVER && !view._show.record);
  }
  assert(bricks::best()==7777);
  Preferences::best=4210;
  nav.active=nullptr;
  puts(keys?"M9 arrows, Center and Enter passed":"T-Deck trackball, drag, tap, pause and banner interception passed");
}
static void rules(){
  Game g;g.newGame();g.adjustAim(300);assert(g.aim==48);g.adjustAim(-500);assert(g.aim==-48);
  unsigned sum=0;
  for(int i=0;i<6;i++){
    assert(g.hitBricks(Game::brickX(i)+9,Game::brickY(2)+6));
    if(g.hp[2][i])g.hitBricks(Game::brickX(i)+9,Game::brickY(2)+6);
    sum+=(g.kind[2][i]==K_STEEL?25:10)*(i<5?i+1:5);
    assert(g.score==sum);
  }
  g.press();g.ball[0].x=g.px;g.ball[0].y=204.9f;g.ball[0].vy=150;g.ball[0].vx=0;
  g.step(.008f);assert(!g.chain && g.bestChain==6 && g.events&E_PADDLE);
  g.px=g.target=L_WALL+PADDLE_W/2.f;g.take(D_WIDE);assert(g.px-g.paddleW()/2>=L_WALL);
  g.newGame();assert(!g.bestChain && !g.chain);
  g.press();g.take(D_SLOW);g.take(D_MULTI);
  for(auto&b:g.ball)assert(b.on && fabsf(hypotf(b.vx,b.vy)-g.speed())<.05f);
  for(int i=0;i<NLEVELS;i++){
    g.level=i;g.loadLevel();assert(g.left && g.state==SERVE);
    g.press();g.left=0;memset(g.hp,0,sizeof g.hp);g.step(.008f);assert(g.state==CLEARED);
    for(int j=0;j<205;j++)g.step(.008f);
    assert(g.level==i+1 && g.left && g.state==SERVE);
  }
  puts("Aim, combo cap and reset, power-ups, all eight layouts and transitions passed");
}
static void shots(){
  std::set<std::vector<uint16_t>> themesSeen;
  BricksView view;
  for(int i=0;i<9;i++){
    theme(i);
    view._show=arcade::Motion{};view._show.clock=1340;
    Game&g=view._g;g=Game{};g.newGame();view._sparks=Sparks{};
    auto save=[&](const char*state){
      screen.fillRect(0,0,320,240,0x1234);
      view.draw(screen);
      auto first=screen.px;writeFrame(std::string(state)+"-"+std::to_string(i));
      uint16_t* cache=view._bg;view._bg=nullptr;
      screen.fillRect(0,0,320,240,0x5baf);view.draw(screen);assert(screen.px==first);view._bg=cache;
      if(!strcmp(state,"play"))themesSeen.insert(first);
    };
    save("title");view.press();save("ready");view.press();
    g.score=325;g.hp[2][5]=g.hp[3][5]=g.hp[3][2]=0;g.hp[1][5]=1;g.left-=3;
    g.chain=3;g.drop[0]={103,137,D_WIDE};
    g.ball[0].x=199;g.ball[0].y=149;
    for(int j=0;j<TRAIL;j++){g.ball[0].tx[j]=199-j*1.15f;g.ball[0].ty[j]=149-j*1.15f;}
    g.burst[0]={217,68,K_AMBER,30};g.nburst=1;
    view._show.advance(g,8);view._sparks.add(g);g.nburst=0;view._sparks.step(.18f);
    view._show.advance(g,180);
    save("play");
    auto brightness=[](uint16_t px){
      int r=((px>>11)&31)*255/31,green=((px>>5)&63)*255/63,b=(px&31)*255/31;
      return (54*r+183*green+19*b)/256;
    };
    // Use the native RGB565 game pixels, before preview encoding. Scan the
    // complete moving-ball area of the unpacked scene, without the sprites.
    int high=0;
    for(int y=31;y<218;y++)for(int x=10;x<312;x++){
      uint16_t c=view._bg[y*320+x];
      high=std::max(high,brightness((uint16_t)((c>>8)|(c<<8))));
    }
    int core=brightness(screen.px[149*320+199]);
    assert(core>=242 && core-high>96);
    printf("Theme %d   ball centre %d, brightest backdrop %d / 255\n",i+1,core,high);
    view._show.hit[0].life=0;
    std::set<std::vector<uint16_t>> sky;
    for(int j=0;j<24;j++){
      view._show.clock=100*j;view.draw(screen);std::vector<uint16_t> crop;
      for(int y=91;y<182;y++)for(int x=12;x<308;x++)if(x<86 || x>228)crop.push_back(screen.px[y*320+x]);
      sky.insert(crop);
    }
    assert(sky.size()>4);
    // Verify the packet stays visible while the scenery moves.
    assert(screen.px[149*320+199]==rmtools::white);
    view.press();save("paused");view.press();
    g.take(D_MULTI);g.take(D_WIDE);g.take(D_SLOW);
    for(int j=0;j<3;j++){
      auto&b=g.ball[j];b.x=120+55*j;b.y=157-20*j;
      for(int k=0;k<TRAIL;k++){b.tx[k]=b.x+(j-1)*k;b.ty[k]=b.y+k;}
    }
    save("multi");g.state=CLEARED;g.stateS=.96f;g.left=0;g.chain=0;
    memset(g.hp,0,sizeof g.hp);for(auto&b:g.ball)b.on=false;for(auto&d:g.drop)d.kind=D_NONE;
    view._sparks=Sparks{};save("clear");
    g.level=2;g.loadLevel();g.hp[5][4]=g.hp[5][3]=g.hp[4][3]=0;g.left-=3;
    g.bestChain=6;g.state=OVER;g.lives=0;g.score=5210;view._best=5210;view._show.record=true;save("over");
    g.score=850;view._best=4210;view._show.record=false;save("retry");
    g.score=0;g.lives=3;g.level=0;
    if(i==0)for(unsigned k=0;k<NLEVELS;k++){
      g.level=k;g.loadLevel();g.press();g.ball[0].y=151;
      view.draw(screen);writeFrame("board-"+std::to_string(k));
    }
    printf("Theme %d   title, serve, live, pause, boosts, clear and both endings passed, %zu moving scenery frames / 24\n",i+1,sky.size());
  }
  assert(themesSeen.size()==9);
  noMemory=true;
  BricksView fallback;assert(!fallback._bg);fallback.draw(screen);fallback.press();fallback.draw(screen);
  noMemory=false;
}
static void sequence(){
  theme(0);Preferences::best=4210;
  BricksView game;
  // A repeatable test run with natural multi and wide drops. Production
  // retains its hardware seed, with no special item or score injection.
  game._g.seed(729);
  bool wide=false,multi=false;
  for(int i=0;i<325;i++){
    if(i==44)game.press();
    if(i==51 || i==56)game.roll(0,-1);
    if(i==64)game.press();
    if(i==246 || i==275)game.press();
    if(game._g.state==PLAY){
      const Ball* target=nullptr;
      for(const auto&b:game._g.ball)if(b.on && b.vy>0 && (!target || b.y>target->y))target=&b;
      if(target){
        float predicted=target->x+(PADDLE_Y-BALL_R-target->y)*target->vx/target->vy;
        if(predicted<L_WALL+3)predicted=2*(L_WALL+3)-predicted;
        if(predicted>R_WALL-3)predicted=2*(R_WALL-3)-predicted;
        game._g.setTarget(predicted+(game._g.left%2?9:-6));
      }else for(const auto&f:game._g.drop)if(f.kind)game._g.setTarget(f.x);
    }
    advance(game,40);game.draw(screen);
    wide|=game._g.wideS>0;
    multi|=game._g.ball[1].on && game._g.ball[2].on;
    if(getenv("RM_GAME_MOVIE"))writeFrame("clip-"+std::to_string(1000+i));
  }
  assert(game._g.score>0 && wide && multi);
  puts("13-second simulation   multiball and wide paddle caught");
  printf("13-second simulation   score %u, lives %u, level %u\n",(unsigned)game._g.score,game._g.lives,game._g.level+1);
}
int main(){
  static_assert(RM_SYSTEM_UI==1,"Unified handheld UI required");
  static_assert(NLEVELS==8,"Check the new courses");
  inputs();rules();shots();sequence();
  printf("Game controller, scene cache and allocation fallback passed. View %zu bytes, rack cache %zu bytes\n",
          sizeof(BricksView),sizeof(arcade::Racks));
}
