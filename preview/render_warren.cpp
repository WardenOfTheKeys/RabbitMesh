// Host renderer for the RabbitMesh handheld companion. Data in the status bar and the
// clock/XP are examples. All pixels below the status bar use the device renderer.
// Usage: ./warren 6 1 4 1 0 9:41pm birthday > greeting.ppm
// theme mood tick frames trigger-frame time [scene|birthday|idle|auto]
#include "themes.h"
#include "warren_companion.h"
#include "rabbitmesh_ui.h"
#include <cstdio>
#include <cstdlib>
#include <cassert>

namespace wc=warrencompanion;
static void status(LGFX& d,const Theme& t) {
  d.fillRect(0,0,320,17,t.panel); d.drawFastHLine(0,17,320,t.line);
  wc::type(d,7,5,"RabbitMesh",t.green);
  wc::type(d,268,5,"87",t.txt);
  d.fillRect(281,5,2,2,t.txt);d.fillRect(285,10,2,2,t.txt);
  for(int j=0;j<5;j++)d.drawPixel(285-j,6+j,t.txt);
  for(int i=0;i<4;i++)d.fillRect(241+5*i,11-3*i,3,4+i*3,t.green);
  d.drawRect(293,4,19,10,t.txt); d.fillRect(312,7,2,4,t.txt);
  d.fillRect(295,6,13,6,t.green);
}
int main(int argc,char** argv) {
  const int id=argc>1?atoi(argv[1]):6, mood=argc>2?atoi(argv[2]):1;
  const int start=argc>3?atoi(argv[3]):4, count=argc>4?atoi(argv[4]):1;
  const int tap=argc>5?atoi(argv[5]):-1;
  const char* show=argc>7?argv[7]:"scene";
  if(id<6 || id>14 || mood<0 || mood>4 || count<1) return 2;
  LGFX d;
  Theme t;
  t.apply(d,THEMES[id].palette,THEMES[id].style);
  t.scene=THEMES[id].scene;
  assert(wc::tile(t.scene)==id-6);
  assert(wc::hit(10,220)==wc::kBack && wc::hit(50,221)==wc::kStats);
  assert(wc::hit(169,221)==wc::kBadges && wc::hit(280,232)==wc::kQuests);
  assert(wc::hit(167,140)==wc::kPet && wc::hit(137,14)==wc::kNone);
  assert(wc::hit(286,193)==wc::kNone);
  static const char* dates[]={"Sun, Dec 27","Sun, Dec 27","Sun, Dec 27","Sat, Oct 31","Thu, Nov 26",
                            "Fri, Dec 25","Thu, Dec 31","Sun, Apr 5","Sat, Jul 4"};
  wc::Player player;
  const bool automatic=!strcmp(show,"auto");
  player.update(id-6,automatic,0);
  if(!automatic)player.clear();
  for(int frame=0;frame<count;frame++) {
    const uint32_t ms=(uint32_t)frame*100;
    const bool due=automatic || (!strcmp(show,"birthday") && frame>=tap);
    if(frame==tap && !strcmp(show,"scene"))player.tap(ms);
    const auto run=player.update(id-6,due,ms);
    int m=mood==4?(frame/20)%4:mood;
    const wc::State s={7,180,400,(uint32_t)(start+frame),(uint8_t)m,
                        argc>6?argv[6]:"9:41pm",argc>6 && !strcmp(argv[6],"--:--")?"":dates[id-6],run};
    status(d,t);
    wc::draw(d,t,s,false);
    rmui::companionNav(d,t);
    assert(d.px[0]==t.panel && d.px[17*320+160]==t.line);
    printf("P6\n320 240\n255\n");
    for(uint16_t c:d.px) {
      const unsigned char buf[]={(unsigned char)((c>>11)*255/31),(unsigned char)(((c>>5)&63)*255/63),
                                 (unsigned char)((c&31)*255/31)};
      fwrite(buf,1,3,stdout);
    }
  }
}
