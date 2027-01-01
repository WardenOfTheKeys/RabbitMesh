// RabbitMesh "Bunny signal" on the T-Deck and ThinkNode M9 (see bunny.h).
#include "bunny.h"
#include <Preferences.h>
#include "app.h"
#include "audio_jingle.h"
#include "backlight.h"
#include "burrow_draw.h"
#include "bunny_core.h"
#include "haptic.h"
#include "history.h"
#include "logstore.h"
#include "node.h"
#include "settings.h"
#include "ui.h"

#if RM_SYSTEM_UI
extern LogStore logs;
extern History history;

namespace bunny {

constexpr int FRIENDS = 6;
constexpr uint32_t SIREN_MS = 30000, AGAIN_MS = 60000;
static bool s_loaded = false, s_on = false, s_loud = true;
static char s_phrase[bunnycore::PHRASE_MAX + 1] = "";
static uint8_t s_who[FRIENDS][32];
static uint8_t s_n = 0;

static void load() {
  if (s_loaded) return;
  s_loaded = true;
  Preferences p;
  if (!p.begin("rm-bunny", true)) return;
  s_on = p.getBool("on", false);
  s_loud = p.getBool("loud", true);
  const String ph = p.isKey("phrase") ? p.getString("phrase", "") : String("");
  strlcpy(s_phrase, ph.c_str(), sizeof s_phrase);
  const size_t n = p.isKey("who") ? p.getBytesLength("who") : 0;
  if (n && n <= sizeof s_who && n % 32 == 0 && p.getBytes("who", s_who, sizeof s_who) == n) s_n = (uint8_t)(n / 32);
  p.end();
}
static void keep() {
  Preferences p;
  if (!p.begin("rm-bunny", false)) return;
  p.putBool("on", s_on);
  p.putBool("loud", s_loud);
  p.putString("phrase", s_phrase);
  if (s_n) p.putBytes("who", s_who, s_n * 32u); else if (p.isKey("who")) p.remove("who");
  p.end();
}
static int find(const uint8_t* pub) { for (int i = 0; i < s_n; i++) if (!memcmp(s_who[i], pub, 32)) return i; return -1; }
bool ready() { load(); return s_on && s_n && bunnycore::good(s_phrase); }
const char* summary() {
  load();
  if (!s_on) return "Off: a siren for your secret phrase";
  if (!bunnycore::good(s_phrase)) return "Pick a secret phrase";
  if (!s_n) return "Pick who can set it off";
  return "Ready: a friend's secret phrase sounds it";
}
void forgetPeople() { load(); s_n = 0; keep(); }

// ---- the siren ------------------------------------------------------------------------------------
static const ToneStep SIREN[] = {{880, 300, 1400}, {1400, 300, 880}, {880, 300, 1400}, {1400, 300, 880}, {1175, 90}, {0, 40}, {1175, 90}, {0, 200}};
static const Jingle SIREN_J = {"bunny", SIREN, sizeof SIREN / sizeof SIREN[0], WAVE_SQUARE, false};
static uint32_t s_until = 0;                       // sounding until then; 0: not
static bool s_ours = false;                        // the volume is ours to put back
static void siren() {
  if (s_loud) { jingle.setVolume(100); s_ours = true; }
  jingle.playNow(&SIREN_J);
}
static void stopSiren() {
  s_until = 0;
  jingle.stop(&SIREN_J);
  if (s_ours) { s_ours = false; app::applySound(); }
}
void tick() {
  if (!s_until) return;
  if ((int32_t)(millis() - s_until) >= 0) { stopSiren(); nav.invalidate(); return; }
  static uint32_t at = 0;                          // muted, it never plays: don't ask every pass
  if (!jingle.playing() && millis() - at > 700) { at = millis(); siren(); haptic.buzz(2); }
}

// ---- the screen -----------------------------------------------------------------------------------
class SignalView : public View {
public:
  SignalView(const uint8_t* pub, const char* name) {
    if (pub) { memcpy(_pub, pub, 32); _real = true; }
    sanitize(name, _name, sizeof _name);
    if (!_name[0]) strlcpy(_name, "A friend", sizeof _name);
  }
  ~SignalView() override { stopSiren(); }
  bool fullScreen() override { return true; }
  bool headerBack() override { return false; }
  bool swipeBack() override { return false; }
  bool coasts() override { return false; }
  bool wantsAllKeys() override { return true; }
  void tick() override { if (s_until) dimmer.note();      // lit while it sounds
    if (!dimmer.asleep() && millis() - _at >= 50) { _at = millis(); dirty = true; } }
  void draw(Canvas& g) override { burrow::ui::signal(g, nav.theme(), _name, s_until != 0, _focus, millis()); }
  void rotate(int d) override { _focus = (_focus + d) & 1; dirty = true; }
  void press() override { choose(_focus); }
  void key(char c) override { if (c == '\n' || c == '\r') press(); else if (c == ' ') choose(1); }
  bool backspace() override { choose(1); return true; }
  bool touch(const TouchEvent& e) override {
    if (e.type == TouchEvent::Tap && e.y >= 196) choose(e.x < 160 ? 0 : 1);
    return true;
  }
private:
  uint8_t _pub[32] = {0};
  char _name[32] = "";
  bool _real = false;
  int _focus = 0;
  uint32_t _at = 0;
  // The first press on "Stop the siren" only stops it: the screen stays to be answered.
  void choose(int i) {
    dirty = true;
    if (i) { if (s_until) { stopSiren(); return; } nav.pop(); return; }
    stopSiren();
    if (!_real) nav.toast("just a test: nothing was sent", 2500);
    else if (g_node && g_node->contact(_pub)) {
      static const char* const T = "On my way!";
      const uint32_t id = history.add(ConvKey::contact(_pub), HF_OUT, ST_SENDING, g_node->name(), T, app::now());
      g_node->sendDM(_pub, T, id);
      nav.toast("sent: On my way!", 2500);
    } else nav.toast("couldn't send: they're not in your contacts", 3000);
    nav.pop();
  }
};

// False when there was no room for the screen (too many open): nothing sounds then.
static bool sound(const uint8_t* pub, const char* name) {
  dimmer.wake();
  View* v = new SignalView(pub, name);
  nav.push(v);
  if (nav.top() != v) return false;
  nav.dismissBanner();                             // an older message's mustn't cover it
  nav.dismissToast();
  s_until = (millis() + SIREN_MS) | 1;
  siren();
  haptic.buzz(3);
  return true;
}

bool onDirectMessage(const uint8_t* pub, const char* name, const char* text) {
  if (!ready() || find(pub) < 0 || !bunnycore::heard(s_phrase, text)) return false;
  // The same friend again within a minute (they sent it twice, or a copy came late): an ordinary message.
  static uint32_t lastAt = 0;
  if (s_until || (lastAt && millis() - lastAt < AGAIN_MS)) return false;
  if (!sound(pub, name)) return false;
  lastAt = max((uint32_t)millis(), (uint32_t)1);
  logs.add(LOG_INFO, "bunny signal set off");
  return true;
}

// ---- settings -------------------------------------------------------------------------------------
static void build(MenuView& m) {
  m.toggle("bunny signal", [] { return s_on; }, [] {
    s_on = !s_on;
    keep();
    if (s_on && !ready()) nav.toast(bunnycore::good(s_phrase) ? "now pick who can set it off" : "now pick a secret phrase", 2500);
  });
  m.value("secret phrase", []() -> String { return s_phrase[0] ? String(s_phrase) : String("none yet"); }, [] {
    prompt("Secret phrase", "tell only the friends you pick", s_phrase, bunnycore::PHRASE_MAX, [](const String& s) {
      if (s.length() && !bunnycore::good(s.c_str())) { nav.toast("make it longer: six letters or more", 3000); return; }
      strlcpy(s_phrase, s.c_str(), sizeof s_phrase);
      keep();
    }, false, true);
  });
  m.toggle("loud, even when muted", [] { return s_loud; }, [] { s_loud = !s_loud; keep(); });
  m.action("see and hear it (a test)", [] { sound(nullptr, "Your best friend"); });
  m.header("who can set it off");
  for (int i = 0; i < s_n; i++) {
    ContactInfo* c = g_node ? g_node->contact(s_who[i]) : nullptr;
    char nm[40];
    sanitize(c ? c->name : "not in contacts", nm, sizeof nm);
    const String name = nm;
    m.value(name, []() -> String { return String("take off"); }, [i, name] {
      confirm("Take them off?", name + " won't be able to set it off", [i] {
        if (i >= s_n) return;
        memmove(s_who[i], s_who[i + 1], (size_t)(s_n - i - 1) * 32);
        s_n--;
        keep();
        nav.top()->resume();                         // the list again, without them
      });
    });
  }
  if (s_n < FRIENDS) m.action("add a friend...", [] {
    app::pickContact("Who can set it off", [](const uint8_t* pub) {
      if (find(pub) >= 0) { nav.toast("they're on the list already"); return; }
      if (s_n >= FRIENDS) return;
      memcpy(s_who[s_n++], pub, 32);
      keep();
      nav.top()->resume();                           // the list again, with them on it
    });
  });
  m.header("how it works");
  m.info("They send you", []() -> String { return String("a direct message with the phrase"); });
  m.info("For emergencies", []() -> String { return String("use MECP or SOS, not this"); });
}
void open() {
  load();
  auto* m = new MenuView("Bunny signal");
  m->rebuild = build;
  build(*m);
  nav.push(m);
}

}  // namespace bunny
#else
namespace bunny {
void open() {}
void tick() {}
bool onDirectMessage(const uint8_t*, const char*, const char*) { return false; }
bool ready() { return false; }
const char* summary() { return ""; }
void forgetPeople() {}
}
#endif
