// Warren's event clock is independent of the XP counters and of real radio work.
#pragma once
#include <stdint.h>
namespace warrencompanion {
enum { kIdle=0, kSceneShow=1, kBirthday=2, kGreeting=80, kHolidayLength=60, kPulseLength=30 };
inline uint8_t showLength(uint8_t kind,int id) {
  return kind==kBirthday ? kGreeting : id>=3 ? kHolidayLength : kPulseLength;
}
struct Show { uint8_t kind, frame; };

// Only the saved local date can start the birthday animation. A tap requests a scene.
class Player {
  int _id=-1;
  bool _birthday=false, _queued=false;
  uint32_t _start=0;
  uint8_t _kind=kIdle;
  void begin(uint32_t now,uint8_t kind) {
    _start=now; _kind=kind; _queued=false;
  }
 public:
  void clear() { _kind=kIdle; _queued=false; }
  void tap(uint32_t now) { if(_kind!=kBirthday)begin(now,kSceneShow); }
  void replay(uint32_t now) { if(_kind==kSceneShow)_start=now; }
  bool performing() const { return _kind!=kIdle; }
  Show update(int id,bool birthday,uint32_t now) {
    const bool entered=id!=_id, newlyDue=birthday&&!_birthday;
    if(!birthday && _kind==kBirthday)clear();
    if(entered || newlyDue) {
      _id=id;
      if(birthday) { begin(now,kBirthday); _queued=id>=3; }
      else if(id>=3) begin(now,kSceneShow);
      else clear();
    }
    _birthday=birthday;
    // No loop or delay. A long sleep skips an expired queued animation.
    if(_kind!=kIdle && now-_start>=100u*showLength(_kind,id)) {
      if(_queued && now-_start<100u*(kGreeting+kHolidayLength)) begin(_start+100u*kGreeting,kSceneShow);
      else clear();
    }
    Show r={_kind,(uint8_t)(_kind ? (now-_start)/100u : 0u)};
    return r;
  }
};
} // namespace warrencompanion
