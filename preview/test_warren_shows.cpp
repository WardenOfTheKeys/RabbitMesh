// Host test for celebration timing, holidays and birthday precedence.
#include "holiday_core.h"
#include "warren_player.h"
#include <cassert>
#include <cstring>
#include <cstdio>
namespace wc=warrencompanion;
int main() {
  using namespace holidaycore;
  struct Case { int m,d,h; };
  const Case samples[]={{10,31,H_HALLOWEEN},{11,26,H_THANKSGIVING},{12,25,H_CHRISTMAS},
                        {12,31,H_NEWYEAR},{1,1,H_NEWYEAR},{4,5,H_EASTER},{7,4,H_JULY4}};
  for(const Case& c:samples) assert(holidayOn(2026,c.m,c.d)==c.h);
  assert(birthdayOn(2,29,2027,2,28));
  assert(!birthdayOn(2,29,2028,2,28) && birthdayOn(2,29,2028,2,29));
  assert(!birthdayOn(0,0,2026,12,25));
  for(int id=0;id<9;id++) {
    wc::Player p;
    const uint32_t t=0xfffff500u; // clock wraps during the first performance
    auto s=p.update(id,false,t);
    assert(s.kind==(id>=3?wc::kSceneShow:wc::kIdle));
    assert(!p.update(id,false,t+6100u).kind);
    p.tap(t+6200u);
    assert(p.update(id,false,t+6400u).frame==2);
    assert(!p.update(id,false,t+12300u).kind);
    s=p.update(id,true,t+14000u);
    assert(s.kind==wc::kBirthday);
    assert(p.update(id,true,t+21999u).frame==79);
    assert(p.update(id,true,t+22000u).kind==(id>=3?wc::kSceneShow:wc::kIdle));
    assert(p.update(id,true,t+28000u).kind==wc::kIdle);
    assert(!p.update(id,true,t+30600u).kind);
    p.tap(t+30900u);
    assert(p.update(id,true,t+31000u).kind==wc::kSceneShow);
    p.replay(t+32000u);
    assert(p.update(id,true,t+32300u).frame==3);
    p.clear();
    assert(!p.update(id,true,t+34100u).kind);
    p.update(id,false,t+35000u);
    assert(p.update(id,true,t+35500u).kind==wc::kBirthday);
    p.replay(t+36000u);p.tap(t+36100u);
    assert(p.update(id,true,t+36200u).frame==7);
    assert(!p.update(id,false,t+36300u).kind);
    wc::Player a;
    assert(a.update(id,true,0).kind==wc::kBirthday);
    assert(!a.update(id,true,19000).kind);
  }
  puts("Calendar, rollover, replay and birthday precedence passed.");
}
