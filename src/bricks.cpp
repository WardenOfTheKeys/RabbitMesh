// RabbitMesh "Burrow Breaker" on the T-Deck and ThinkNode M9 (see bricks.h).
#include "bricks.h"
#include <Preferences.h>
#include <esp_heap_caps.h>
#include "app.h"
#include "backlight.h"    // the idle dimmer: the game holds while the screen is dark
#include "audio_jingle.h"
#include "ui.h"
#include "bricks_core.h"
#include "bricks_draw.h"
#include "bricks_arcade.h"

namespace bricks {

// Short blips: the player starts the codec for each, so they're kept few and short, and one
// asked for while another plays is simply skipped.
static ToneStep s_blip[] = {{900, 14}};
static const Jingle BLIP_J = {"bb-blip", s_blip, 1, WAVE_SQUARE, false};
static const ToneStep s_pick[] = {{880, 40}, {1320, 60}};
static const Jingle PICK_J = {"bb-pick", s_pick, 2, WAVE_TRIANGLE, false};
static const ToneStep s_lost[] = {{330, 90, 110}};
static const Jingle LOST_J = {"bb-lost", s_lost, 1, WAVE_SQUARE, false};
static const ToneStep s_clear[] = {{660, 70}, {880, 70}, {1320, 140}};
static const Jingle CLEAR_J = {"bb-clear", s_clear, 3, WAVE_TRIANGLE, false};
static const ToneStep s_over[] = {{440, 120}, {330, 120}, {220, 240}};
static const Jingle OVER_J = {"bb-over", s_over, 3, WAVE_TRIANGLE, false};

static constexpr uint32_t STEP_MS = 8;            // the game moves in steps of 8 ms
static constexpr float ROLL_PX = 18.0f;           // one trackball click moves the board this far

static long s_bestKnown = -1;              // the best score, for the Deck tile (-1: not read yet)

class BricksView : public View {
public:
  BricksView() {
    Preferences p;
    if (p.begin("rm-game", true)) { _best = p.getULong("best", 0); _sound = p.getBool("sound", true); p.end(); }
    _saved = _best; _savedSound = _sound;
    // the background, unpacked once (150 KB, in PSRAM): each frame is then one copy of it
    _bg = (uint16_t*)heap_caps_malloc(bricksart::W * bricksart::H * 2, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
#if RM_SYSTEM_UI
    _runBest=_best;
#else
    if (_bg) unpackBackground(_bg);
#endif
    _g.seed(esp_random());
    _g.newGame();
    _last = millis();
  }
  ~BricksView() override { save(); if (_bg) heap_caps_free(_bg); }

  void tick() override {
    const uint32_t now = millis();
    uint32_t el = now - _last;
    _last = now;
    if (dimmer.asleep()) { if (_g.state == PLAY) _g.pause(); return; }   // the screen went dark: hold it
#if RM_SYSTEM_UI
    if (_show.cover) {
      _show.clock+=el;
      if(now-_drawn>=66){dirty=true;_drawn=now;}
      return;
    }
    if (_g.state==PAUSED || _g.state==OVER) return;
#endif
    if (el > 100) el = 100;                                              // a slow loop pass: don't jump
    _acc += el;
    uint16_t ev = 0;
    while (_acc >= STEP_MS) {
      _acc -= STEP_MS;
      _g.step(STEP_MS / 1000.0f);
      ev |= _g.events;
      _sparks.add(_g);
      _sparks.step(STEP_MS / 1000.0f);
#if RM_SYSTEM_UI
      _show.advance(_g,STEP_MS);
#endif
    }
    if (ev) sounds(ev);
    if (ev & E_OVER) {
#if RM_SYSTEM_UI
      _show.record=(_g.score>_runBest);
#endif
      save();
      dirty=true;
    }
    if (now - _drawn >= 30) { _drawn = now; dirty = true; }
  }
  void resume() override { if (_g.state == PLAY) _g.pause(); _last = millis(); dirty = true; }

  // The whole screen, as the art has it: its own title bar where the status bar and header
  // would be. Toasts and message banners still show over it.
  void draw(Canvas& g) override {
#if RM_SYSTEM_UI
    arcade::frame(g,nav.theme(),_show,_g,_sparks,_bg,_best,_sound);
#else
    if (!_bg) g.fillScreen(bricksart::C_BG);
    bricks::draw(g,_g,_sparks,_bg,_best,_sound);
#endif
  }

  bool headerBack() override {return false;}
  bool swipeBack() override {return false;} // Edge-to-edge paddle swipes stay in the game.
  void rotate(int d) override { roll(d,0); }
  bool roll(int dx,int dy) override {
    if(_g.state==SERVE || _g.state==PLAY){
#if RM_SYSTEM_UI
      if(dx||dy)_show.cover=false;
#endif
      if(dx)_g.nudge(dx*ROLL_PX);
      else if(dy)_g.adjustAim(dy);
      dirty=true;
    }
    return true;
  }
  void press() override {
#if RM_SYSTEM_UI
    if(_show.cover){_show.cover=false;_last=millis();dirty=true;return;}
    if(_g.state==OVER){
      _runBest=_best;
      _show.record=false;
      _show.impactMs=_show.catchMs=_show.flashMs=0;
      for(auto& q:_sparks.p)q.life=0;
      for(auto& h:_show.hit)h.life=0;
    }
    if(_g.state==PLAY)_g.pause(); else _g.press();
#else
    _g.press();
#endif
    _last=millis();_acc=0;dirty=true;
  }
  void key(char c) override {
    switch (tolower((unsigned char)c)) {
      case 'a': case 'j': case ',': roll(-1,0);break;
      case 'd': case 'l': case '.': roll(1,0);break;
      case ' ': case '\n': case '\r': press();break;
      case 'p': if(_g.state==PLAY || _g.state==PAUSED){_g.pause();_acc=0;_last=millis();} break;
      case 's':
        _sound = !_sound;
        nav.toast(_sound ? "sound on" : "sound off", 1200);
        save();
        break;
    }
    dirty = true;
  }
  bool touch(const TouchEvent& e) override {
#if RM_SYSTEM_UI
    if(_show.cover || _g.state==PAUSED || _g.state==OVER){
      if(e.type==TouchEvent::Tap)press();
      return true;
    }
#endif
    if(_g.state==CLEARED)return true;
    if(e.type==TouchEvent::Tap){
      if(_g.state==SERVE || (e.x>=278 && e.y<35))press();
      else _g.setTarget(e.x);
      return true;
    }
    if(e.type==TouchEvent::Drag || (e.type==TouchEvent::Down && e.y>=35 && _g.state==PLAY)){
      _g.setTarget(e.x);
      return true;
    }
    return e.type==TouchEvent::Down;
  }
  bool wantsAllKeys() override { return true; }   // a, d, p, s are the game's
  bool coasts() override { return false; }
  bool fullScreen() override { return true; }     // its own title bar: score and lives where the battery would be

private:
#if RM_SYSTEM_UI
  arcade::Motion _show;
  uint32_t _runBest=0;
#endif
  Game _g;
  Sparks _sparks;
  uint16_t* _bg = nullptr;
  uint32_t _best = 0, _last = 0, _acc = 0, _drawn = 0, _saved = 0;
  bool _sound = true;

  void sounds(uint16_t ev) {
    if (!_sound) return;
    if (ev & E_OVER) jingle.playSmall(&OVER_J);
    else if (ev & E_CLEAR) jingle.playSmall(&CLEAR_J);
    else if (ev & E_LOST) jingle.playSmall(&LOST_J);
    else if (ev & E_PICKUP) jingle.playSmall(&PICK_J);
    else if (ev & (E_BRICK | E_ICE)) { s_blip[0].freq = (ev & E_ICE) ? 1400 : 900; jingle.playSmall(&BLIP_J); }
    else if (ev & E_PADDLE) { s_blip[0].freq = 520; jingle.playSmall(&BLIP_J); }
  }
  // The best score and the sound setting, kept across restarts (written only when they change).
  void save() {
    if (_g.score > _best) _best = _g.score;
    if (_best == _saved && !_soundDirty()) return;
    Preferences p;
    if (!p.begin("rm-game", false)) return;
    p.putULong("best", _best);
    p.putBool("sound", _sound);
    p.end();
    _saved = _best;
    _savedSound = _sound;
    s_bestKnown = _best;
  }
  bool _savedSound = true;
  bool _soundDirty() const { return _sound != _savedSound; }
};

void open() { nav.push(new BricksView()); }

unsigned long best() {
  if (s_bestKnown < 0) {                         // read once; save() keeps it current after that
    Preferences p;
    s_bestKnown = p.begin("rm-game", true) ? (long)p.getULong("best", 0) : 0;
    p.end();
  }
  return (unsigned long)s_bestKnown;
}

}  // namespace bricks
