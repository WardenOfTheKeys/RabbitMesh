// Run with preview/startup.sh. Exercise the actual boot entry point,
// progress steps, theme refresh and 41 x 9 animation against the host display.
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include "themes.h"
#include "bootscreen.h"
#include "rabbitmesh_splash.h"
#if !RM_THEMED_BOOT
#error Expected a RabbitMesh startup target
#endif

LGFX display;
Theme theme;
static uint32_t atMs=0;
static uint32_t millis(){return atMs;}
static int held=0, frames=0;
static bool canAllocate=true, taskDone=false;
static bool s_animRun=false;
static int s_animDone=1;
struct BootBusLock {
  BootBusLock(){assert(!held);held++;}
  ~BootBusLock(){assert(held==1);held--;}
};
class Canvas:public LGFX {
public:
  void setColorDepth(int bits){assert(bits==16);}
  bool createSprite(int w,int h){
    assert(w==41 && h==9);W=w;H=h;px.resize(w*h);return canAllocate;
  }
  void pushSprite(LGFX* screen,int x,int y){
    assert(held==1 && screen==&display && x==rmstart::lensX && y==rmstart::lensY);
    for(int i=0;i<W*H;i++)screen->drawPixel(x+i%W,y+i/W,px[i]);
    frames++;
  }
  void deleteSprite(){px.clear();}
};
static int pdMS_TO_TICKS(int n){return n;}
static void vTaskDelay(int n){
  assert(!held && n==40);
  atMs+=n;
  if(frames>=60)s_animRun=false;
}
static void xSemaphoreGive(int sem){assert(sem==s_animDone && !held);taskDone=true;}
static void vTaskDelete(void*){assert(taskDone);}
#include "anim.inc"
struct SerialStub { template<class... A> void printf(const char*, A...){} } Serial;
namespace boot {
#include "entry.inc"
}
#include "steps.inc"

static void save(const char* dir,const char* stem,int n){
  char name[1024];
  const int len=snprintf(name,sizeof(name),"%s/%s-%02d.ppm",dir,stem,n);
  assert(len>0 && (unsigned)len<sizeof(name));
  FILE* f=fopen(name,"wb");assert(f);
  fprintf(f,"P6\n320 240\n255\n");
  for(uint16_t c:display.px){
    const uint8_t bytes[]={(uint8_t)((c>>11)*255/31),(uint8_t)((c>>5&63)*255/63),(uint8_t)((c&31)*255/31)};
    assert(fwrite(bytes,1,3,f)==3);
  }
  assert(!fclose(f));
}
static void use(int id) {
  theme.apply(display,THEMES[id].palette,THEMES[id].style);
  theme.scene=THEMES[id].scene;
}
static bool onLens(int x,int y){
  return x>=rmstart::lensX && x<rmstart::lensX+rmstart::lensW &&
         y>=rmstart::lensY && y<rmstart::lensY+rmstart::lensH;
}
static void start(int id){
  s_bootStep=0;s_bootErrY=boot::ERR_Y0;
  use(id);
  assert(warrencompanion::tile(theme.scene)==id-6);
  boot::drawLogo(display);
}
int main(int argc,char** argv){
  assert(argc==2);
  const char* out=argv[1];
  std::vector<uint16_t> last;
  for(int id=6;id<=14;id++){
    start(id);
    auto original=display.px;
    assert(last.empty() || original!=last);
    last=original;
    for(bool ok: {false,true}){
      frames=0;taskDone=false;canAllocate=ok;s_animRun=true;
      bootAnimTask(nullptr);
      assert(taskDone && frames==(ok?61:0) && original==display.px);
    }
    bool changed=false;
    for(uint32_t ms=0;ms<2400;ms+=40){
      rmstart::visor(display,rmstart::lensX,rmstart::lensY,ms,true);
      for(int i=0;i<320*240;i++)if(original[i]!=display.px[i]){
        changed=true;
        assert(onLens(i%320,i/320));
      }
    }
    assert(changed);
    rmstart::visor(display,rmstart::lensX,rmstart::lensY,0,false);
    assert(original==display.px);
    for(int n=1;n<=BOOT_STEPS;n++){
      atMs+=120;
      bootStep(n==BOOT_STEPS?"ready":"check",true);
      for(int x=0;x<boot::BAR_W-2;x++){
        uint16_t c=display.px[(boot::BAR_Y+2)*320+boot::BAR_X+1+x];
        assert(c==(x<(boot::BAR_W-2)*n/BOOT_STEPS?theme.green:theme.bg));
      }
      if(n==7){
        rmstart::visor(display,rmstart::lensX,rmstart::lensY,600,true);
        save(out,"theme",id);
        rmstart::visor(display,rmstart::lensX,rmstart::lensY,0,false);
      }
    }
    save(out,"ready",id);
    const auto normal=display.px;
    holidaycore::birthdayToday()=true;
    start(id);
    for(int n=1;n<BOOT_STEPS;n++)bootStep("check",true);
    bootStep("ready",true);
    assert(normal!=display.px);
    for(int i=0;i<320*240;i++)if(display.px[i]!=normal[i]){
      assert(!onLens(i%320,i/320) && i/320<rmstart::artH);
    }
    save(out,"birthday",id);
    holidaycore::birthdayToday()=false;
    // A first failure must clear all of the footer text before error lines.
    start(id);bootStep("test",false);
    assert(s_bootErrY==boot::ERR_Y0+14);
    for(int i=206*320;i<240*320;i++)assert(display.px[i]==theme.bg);
    // Simulate an already displayed warning as a marker in the message area.
    display.fillRect(20,210,80,9,theme.amber);
    auto before=display.px;
    uint8_t prior=theme.scene;use(id==14?6:id+1);
    refreshBootScene(prior);
    assert(before[100]!=display.px[100] || before[120*320+240]!=display.px[120*320+240]);
    assert(display.px[200*320+41]==theme.green);
    bootStep("ready",true);
    assert(std::equal(before.begin()+206*320,before.end(),display.px.begin()+206*320));
  }
  start(6);
  for(int f=0;f<36;f++){
    atMs=80u*f;
    if(f<30){
      while(s_bootStep<(f+1)*11/30)bootStep("check",true);
      rmstart::visor(display,rmstart::lensX,rmstart::lensY,atMs,true);
    }
    if(f==30){
      bootStep("ready",true);
      rmstart::visor(display,rmstart::lensX,rmstart::lensY,0,false);
    }
    save(out,"frame",f);
  }
  fprintf(stderr,"9 themes, meter steps, birthday reveal, animation, allocation failure and warnings passed.\n");
}
