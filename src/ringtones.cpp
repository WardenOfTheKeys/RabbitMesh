// RabbitMesh ringtones (see ringtones.h): what's kept, playing them, the list and the composer.
#include "ringtones.h"
#include <Preferences.h>
#include <SD.h>
#include <esp_heap_caps.h>
#include <nvs.h>
#include <vector>
#include "app.h"
#include "audio_jingle.h"
#include "backlight.h"
#include "board_pins.h"
#include "burrow_draw.h"
#include "dataio.h"
#include "logstore.h"
#include "needs.h"
#include "node.h"
#include "sendto.h"
#include "settings.h"
#include "ui.h"

#if RM_SYSTEM_UI
extern LogStore logs;
extern History history;

namespace ringtones {
using namespace ringcore;

// ---- the tunes -------------------------------------------------------------------------------------
// Written for RabbitMesh.
static const char* const BUILT_IN[] = {
  "Carrot Hop:d=8,o=5,b=170:c,e,g,e,4c6,p,g,2c6",
  "Neon Doorbell:d=8,o=6,b=125:e,16p,c,16p,4g5,p,16c,16e,4g",
  "Moon Lullaby:d=4,o=5,b=104:g,8e,c6,8b,a,8g,2e",
  "Packet Dash:d=16,o=6,b=170:c,e,g,c7,p,g,c7,8e7,p,c7,4g",
  "Burrow Knock:d=16,o=5,b=140:8c,c,c,p,8g,8p,8g,8c6",
  "Ears Up:d=32,o=6,b=150:c,e,g,c7,8p,c,e,g,8c7",
};
constexpr int BUILT = sizeof BUILT_IN / sizeof BUILT_IN[0], OWN = 8, OWN_ID = 100, OWN_ID_LAST = 250;
constexpr uint32_t RING_MS = 9000;                 // as an alert: a long tune stops here
constexpr int SEND_MAX = 150;                      // letters in one mesh message, with room to spare
static const char* const NS = "rm-ring";
static const char* const NS_CHAT = "rm-ringc";
static const char* const DIR = "/rabbit/ringtones";

// A tune is known by a number that's never given to another while a chat might still use it:
// 1.. the built-in ones, 100-250 your own.
struct Own { uint8_t id = 0; Tune t; };
static Own* s_own = nullptr;
static uint8_t s_changes = 0;                      // the list on the screen is out of date
static uint8_t s_use[USES] = {0, 0, 0}, s_voice = 0, s_lastId = OWN_ID - 1;

static void slotKey(int i, char* k) { k[0] = 't'; k[1] = (char)('0' + i); k[2] = 0; }
static bool load() {
  if (s_own) return true;
  void* m = heap_caps_calloc(OWN, sizeof(Own), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!m) m = calloc(OWN, sizeof(Own));
  if (!m) return false;
  s_own = new (m) Own[OWN];
  Preferences p;
  if (!p.begin(NS, true)) return true;
  if (p.getBytesLength("use") == sizeof s_use) p.getBytes("use", s_use, sizeof s_use);
  s_voice = p.getUChar("voice", 0) % 3;
  s_lastId = p.getUChar("last", OWN_ID - 1);
  for (int i = 0; i < OWN; i++) {
    char k[8];
    slotKey(i, k);
    uint8_t b[BLOB_HEAD + 2 * NOTES_MAX];
    const size_t n = p.isKey(k) ? p.getBytesLength(k) : 0;
    if (!n || n > sizeof b || p.getBytes(k, b, sizeof b) != n) continue;
    if (b[BLOB_HEAD - 1] >= OWN_ID && b[BLOB_HEAD - 1] <= OWN_ID_LAST && ringcore::load(b, n, s_own[i].t)) s_own[i].id = b[BLOB_HEAD - 1];
  }
  p.end();
  return true;
}
static int slotOf(uint8_t id) { if (id >= OWN_ID && load()) for (int i = 0; i < OWN; i++) if (s_own[i].id == id) return i; return -1; }
static int freeSlot() { if (load()) for (int i = 0; i < OWN; i++) if (!s_own[i].id) return i; return -1; }
static bool get(uint8_t id, Tune& t) {
  if (id >= 1 && id <= BUILT) return !parse(BUILT_IN[id - 1], t);
  const int i = slotOf(id);
  if (i < 0) return false;
  t = s_own[i].t;
  return true;
}
static bool exists(uint8_t id) { return (id >= 1 && id <= BUILT) || slotOf(id) >= 0; }
static String nameOf(uint8_t id) {
  static Tune t;
  return get(id, t) ? String(t.name) : String("");
}
static bool keepSlot(int i) {
  uint8_t b[BLOB_HEAD + 2 * NOTES_MAX];
  const size_t n = save(s_own[i].t, b);
  b[BLOB_HEAD - 1] = s_own[i].id;
  char k[8];
  slotKey(i, k);
  Preferences p;
  if (!p.begin(NS, false)) return false;
  const bool ok = p.putBytes(k, b, n) == n;
  p.putUChar("last", s_lastId);
  p.end();
  s_changes++;
  return ok;
}
static void keepUse() { Preferences p; if (p.begin(NS, false)) { p.putBytes("use", s_use, sizeof s_use); p.putUChar("voice", s_voice); p.end(); } }

// Saves t: over the tune `id`, or as a new one (0). The tune's number, or 0 when it wasn't saved.
static uint8_t store(const Tune& t, uint8_t id = 0) {
  if (!t.n || !load()) return 0;
  int i = slotOf(id);
  if (i < 0) {
    i = freeSlot();
    if (i < 0) { nav.toast("8 of your own is all that fits: delete one first", 3500); return 0; }
    do s_lastId = s_lastId >= OWN_ID_LAST || s_lastId < OWN_ID ? OWN_ID : s_lastId + 1; while (slotOf(s_lastId) >= 0);
    s_own[i].id = s_lastId;
    id = 0;
  }
  const Own was = s_own[i];
  s_own[i].t = t;
  if (!s_own[i].t.name[0]) snprintf(s_own[i].t.name, sizeof s_own[i].t.name, "My tune %u", (unsigned)(uint8_t)(i + 1));
  if (keepSlot(i)) return s_own[i].id;
  if (id) s_own[i] = was; else s_own[i].id = 0;
  logs.add(LOG_WARN, "ringtone not saved: settings memory full");
  nav.toast("couldn't save it: the settings memory is full", 3500);
  return 0;
}

// ---- one chat's own --------------------------------------------------------------------------------
static void chatKey(const ConvKey& k, char* out) {
  snprintf(out, 16, "%u%02x%02x%02x%02x%02x%02x", k.type, k.id[0], k.id[1], k.id[2], k.id[3], k.id[4], k.id[5]);
}
struct Cached { ConvKey k; uint8_t id; };
static Cached s_cache[16];
static uint8_t s_cached = 0;
static uint8_t chatId(const ConvKey& k) {
  for (int i = 0; i < s_cached; i++) if (s_cache[i].k == k) return s_cache[i].id;
  char key[16];
  chatKey(k, key);
  uint8_t id = 0;
  Preferences p;
  if (p.begin(NS_CHAT, true)) { id = p.isKey(key) ? p.getUChar(key, 0) : 0; p.end(); }
  s_cache[s_cached < 16 ? s_cached++ : esp_random() % 16] = {k, id};
  return id;
}
static void setChatId(const ConvKey& k, uint8_t id) {
  char key[16];
  chatKey(k, key);
  Preferences p;
  if (p.begin(NS_CHAT, false)) { if (id) p.putUChar(key, id); else if (p.isKey(key)) p.remove(key); p.end(); }
  s_cached = 0;
}
void forgetChats() {
  Preferences p;
  if (p.begin(NS_CHAT, false)) { p.clear(); p.end(); }
  s_cached = 0;
}
// A tune is deleted: whatever used it goes back to the theme's sound.
static void forgetUses(uint8_t id) {
  for (uint8_t& u : s_use) if (u == id) u = 0;
  keepUse();
  std::vector<String> keys;
  for (nvs_iterator_t it = nvs_entry_find("nvs", NS_CHAT, NVS_TYPE_U8); it; it = nvs_entry_next(it)) {
    nvs_entry_info_t e;
    nvs_entry_info(it, &e);
    keys.push_back(e.key);
  }
  Preferences p;
  if (keys.empty() || !p.begin(NS_CHAT, false)) return;
  for (auto& k : keys) if (p.getUChar(k.c_str(), 0) == id) p.remove(k.c_str());
  p.end();
  s_cached = 0;
}

// ---- playing ---------------------------------------------------------------------------------------
// The player reads the notes while it plays them, so a new tune never goes where the one still
// sounding is: three places, taken in turn.
struct Player { ToneStep steps[2 * NOTES_MAX]; Jingle j; };
static Player* s_play = nullptr;
static const Jingle* s_now = nullptr;           // the last one started
static uint32_t s_startedAt = 0;
static bool s_alert = false;

static bool start(const Tune& t, int from, uint32_t maxMs) {
  if (!s_play) {
    void* m = heap_caps_calloc(3, sizeof(Player), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!m) return false;
    s_play = new (m) Player[3];
  }
  Player* p = nullptr;
  for (int i = 0; i < 3; i++) if (!jingle.isPlaying(&s_play[i].j)) { p = &s_play[i]; break; }
  if (!p) return false;
  int n = 0;
  play(t, from, maxMs, [&](int f, uint32_t ms) { if (n < 2 * NOTES_MAX) p->steps[n++] = ToneStep((uint16_t)f, (uint16_t)(ms > 65000 ? 65000 : ms)); });
  if (!n) return false;
  static const uint8_t WAVES[] = {WAVE_SQUARE, WAVE_TRIANGLE, WAVE_CHIME};
  p->j = Jingle{"ringtone", p->steps, (uint8_t)n, WAVES[s_voice], s_voice == 2};
  // Only over a tune of ours: a siren or another sound already going isn't cut off for one.
  if (s_now && jingle.isPlaying(s_now)) jingle.playNow(&p->j); else jingle.play(&p->j);
  if (!jingle.isPlaying(&p->j)) return false;
  s_now = &p->j;
  s_startedAt = millis();
  return true;
}
static bool playingNow() { return s_now && jingle.isPlaying(s_now); }
void hush() { if (playingNow()) jingle.stop(s_now); s_alert = false; }
bool ringing() { return s_alert && playingNow(); }
// To hear it: says so when it can't be heard.
static bool hear(const Tune& t, int from = 0) {
  if (!ui_settings.sound || !ui_settings.volume) { nav.toast("sounds are off (Settings > Sound)", 2500); return false; }
  s_alert = false;
  return start(t, from, 0);
}
static uint32_t noteAt(const Tune& t, int from, int& note) {      // which note is sounding now
  uint32_t ms = millis() - s_startedAt;
  ms = ms > 60 ? ms - 60 : 0;                                     // the player opens with 60 ms of quiet
  for (note = from; note < t.n; note++) { const uint32_t d = noteMs(t, t.note[note]); if (ms < d) return ms; ms -= d; }
  note = t.n - 1;
  return ms;
}

bool ring(const ConvKey& chat, Use use) {
  if (!load()) return false;
  static Tune t;
  uint8_t id = chatId(chat);
  if (!id || !exists(id)) id = s_use[use];
  if (!id || !get(id, t)) return false;
  if (!ui_settings.sound || !ui_settings.volume) return true;     // it has one, and it's muted: no theme sound either
  if (!start(t, 0, RING_MS)) return false;
  s_alert = true;
  return true;
}

// ---- for the chats' own menus ----------------------------------------------------------------------
bool isTune(const char* text) { static Tune t; return ringcore::isTune(text, t); }
void saveFrom(const char* text) {
  static Tune t;
  if (parse(text, t)) { nav.toast("that isn't a ringtone"); return; }
  if (store(t)) { hear(t); nav.toast((String("saved: ") + t.name).c_str(), 2500); }
}
String nameFor(const ConvKey& chat) {
  const uint8_t id = chatId(chat);
  return id && exists(id) ? nameOf(id) : String("same as everyone");
}
const char* summary() {
  static char b[28];
  if (!load()) return "Make your own";
  int n = 0;
  for (int i = 0; i < OWN; i++) n += s_own[i].id != 0;
  if (!n) return "Make your own";
  snprintf(b, sizeof b, "%d of your own", n);
  return b;
}

// ---- the composer ----------------------------------------------------------------------------------
class ComposerView : public View {
public:
  // id: the tune being changed; 0: a new one, starting from `t`.
  ComposerView(uint8_t id, const Tune& t) : _id(id), _t(t) { _cur = _t.n; if (_t.n) { const Note& n = _t.note[_t.n - 1]; _len = n.len; if (n.pitch) _oct = n.oct; } }
  ~ComposerView() override { hush(); if (_changed && _t.n) keep(); }
  bool wantsAllKeys() override { return true; }
  bool swipeBack() override { return false; }
  bool coasts() override { return false; }
  void draw(Canvas& g) override {
    ui_draw(g);
  }
  void tick() override {
    if (!_playing) return;
    if (!playingNow()) { _playing = false; dirty = true; return; }
    int n;
    noteAt(_t, _from, n);
    if (n != _at) { _at = n; dirty = true; }
  }
  void rotate(int d) override { roll(d, 0); }
  bool roll(int dx, int dy) override {
    if (dx) { quiet(); _cur = constrain(_cur + dx, 0, _t.n); }
    else if (dy && _cur > 0) {                       // up is higher; a rest has nothing to tune
      Note& n = _t.note[_cur - 1];
      if (shift(n, dy < 0 ? 1 : -1)) { _oct = n.oct; _changed = true; blip(n); }
    }
    dirty = true;
    return true;
  }
  void press() override { more(); }
  bool backspace() override {
    if (_playing) { quiet(); return true; }
    if (!_cur) return false;                         // nothing before the cursor: leave (it saves itself)
    remove();
    return true;
  }
  void key(char c) override {
    c = (char)tolower((unsigned char)c);
    static const char L[] = "c.d.ef.g.a.b";
    const char* at = c >= 'a' && c <= 'g' ? strchr(L, c) : nullptr;
    if (at) { add((uint8_t)(at - L + 1)); return; }
    switch (c) {
      case ' ': playStop(); break;
      case '\n': case '\r': more(); break;
      case 'r': case '-': add(0); break;
      case 's': case '#': if (_cur > 0) { Note& n = _t.note[_cur - 1]; if (shift(n, 1)) { _changed = true; blip(n); } } break;
      case 'x': case '.': dot(); break;
      case 'o': _oct = _oct >= OCT_HIGH ? OCT_LOW : _oct + 1; break;
      case 'k': length(max(0, _len - 1)); break;
      case 'l': length(min(5, _len + 1)); break;
      case '1': length(0); break;
      case '2': length(1); break;
      case '4': length(2); break;
      case '8': length(3); break;
      case '6': length(4); break;
      case '3': length(5); break;
      case 'm': more(); break;
      default: return;
    }
    dirty = true;
  }
  bool touch(const TouchEvent& e) override {
    using namespace burrow::ui;
    if (e.type == TouchEvent::Down) { _dragX = e.x; return true; }
    if (e.type == TouchEvent::Drag && e.y0 >= 42 && e.y0 < 106) {   // the picture slides under the finger
      const int n = (_dragX - e.x) / 16;
      if (n) { quiet(); _cur = constrain(_cur + n, 0, _t.n); _dragX -= n * 16; dirty = true; }
      return true;
    }
    if (e.type != TouchEvent::Tap) return true;
    const int h = composerHit(e.x, e.y);
    if (h >= CH_KEY && h < CH_KEY + 12) add((uint8_t)(h - CH_KEY + 1));
    else if (h >= CH_LEN && h < CH_LEN + 6) length(h - CH_LEN);
    else switch (h) {
      case CH_DOT: dot(); break;
      case CH_REST: add(0); break;
      case CH_DEL: if (_cur) remove(); break;
      case CH_OCT_DOWN: _oct = max((int)OCT_LOW, _oct - 1); break;
      case CH_OCT_UP: _oct = min((int)OCT_HIGH, _oct + 1); break;
      case CH_PLAY: playStop(); break;
      case CH_MORE: more(); break;
      default: break;
    }
    dirty = true;
    return true;
  }
private:
  uint8_t _id;
  Tune _t;
  int _cur = 0, _len = 3, _oct = 5, _at = -1, _from = 0, _dragX = 0;
  bool _dot = false, _playing = false, _changed = false;

  void ui_draw(Canvas& g) {
    const burrow::ui::ComposerShow v = {&_t, _cur, _len, _oct, _dot, _playing ? _at : -1, millis(), _changed};
    burrow::ui::composer(g, nav.theme(), v);
  }
  void keep() { const uint8_t id = store(_t, _id); if (id) { _id = id; _changed = false; } }
  void quiet() { if (_playing) { hush(); _playing = false; } }
  void blip(const Note& n) {                         // the note just entered, briefly
    static Tune one;
    one.n = 1; one.bpm = 120; one.note[0] = n; one.note[0].len = 3; one.note[0].dot = 0;
    if (n.pitch && ui_settings.sound && ui_settings.volume) start(one, 0, 0);
  }
  void add(uint8_t pitch) {
    quiet();
    if (_t.n >= NOTES_MAX) { nav.toast("100 notes is all a tune can hold", 2200); return; }
    memmove(&_t.note[_cur + 1], &_t.note[_cur], (size_t)(_t.n - _cur) * sizeof(Note));
    _t.note[_cur] = {pitch, (uint8_t)_oct, (uint8_t)_len, (uint8_t)_dot};
    _t.n++; _cur++;
    _changed = true;
    blip(_t.note[_cur - 1]);
    dirty = true;
  }
  void remove() {
    quiet();
    memmove(&_t.note[_cur - 1], &_t.note[_cur], (size_t)(_t.n - _cur) * sizeof(Note));
    _t.n--; _cur--;
    _changed = true; dirty = true;
  }
  // The length and the dot are for the next note, and for the one at the cursor when it's in the middle.
  void length(int l) { _len = l; if (_cur > 0 && _cur < _t.n) { _t.note[_cur - 1].len = (uint8_t)l; _changed = true; } }
  void dot() { _dot = !_dot; if (_cur > 0 && _cur < _t.n) { _t.note[_cur - 1].dot = _dot; _changed = true; } }
  void playStop() {
    if (_playing) { quiet(); return; }
    if (!_t.n) return;
    _from = _cur >= _t.n ? 0 : _cur;                 // from the cursor, or all of it from the end
    _playing = hear(_t, _from);
    _at = _from;
  }
  void more() {
    quiet();
    auto* m = new MenuView("Ringtone maker");
    m->value("name", [this]() -> String { return String(_t.name[0] ? _t.name : "not named yet"); }, [this] {
      prompt("Ringtone name", "up to 15 letters", _t.name, TITLE_MAX, [this](const String& s) { setName(_t, s.c_str()); _changed = true; });
    });
    m->adjust("speed", [this]() -> String { return String(_t.bpm) + " bpm"; },
              [this](int d) { _t.bpm = (uint16_t)constrain(_t.bpm + d * 5, BPM_LOW, BPM_HIGH); _changed = true; });
    m->action("write it as text (rtttl)", [this] {
      static char b[NOTES_MAX * 8 + 40];
      b[0] = 0;
      if (_t.n) format(_t, b, sizeof b);
      prompt("Ringtone as text", "name:d=8,o=5,b=120:c,e,g", b, sizeof b - 1, [this](const String& s) {
        const char* why = parse(s.c_str(), _t);
        if (why) nav.toast(why, 4000);
        else { _cur = _t.n; _changed = true; nav.pop(); }
      });
    });
    m->action("start over", [this] { confirm("Start over?", "all the notes go", [this] { _t.n = 0; _cur = 0; _changed = true; nav.pop(); }); });
    m->action("leave without saving", [this] { _changed = false; nav.pop(); nav.pop(); });
    m->header("keys");
    m->info("a to g, r", []() -> String { return String("notes, and a rest"); });
    m->info("k and l", []() -> String { return String("longer, shorter"); });
    m->info("o, s, x", []() -> String { return String("octave, sharp, dot"); });
    m->info("up and down", []() -> String { return String("tune the note"); });
    m->info("space", []() -> String { return String("play and stop"); });
    nav.push(m);
  }
};

// ---- sharing and the SD card -----------------------------------------------------------------------
static void send(uint8_t id) {
  static Tune t;
  static char b[NOTES_MAX * 8 + 40];
  if (!get(id, t) || !format(t, b, sizeof b)) return;
  if ((int)strlen(b) > SEND_MAX) {
    nav.toast((String("too long for one message: ") + strlen(b) + " letters, " + SEND_MAX + " fit").c_str(), 4000);
    return;
  }
  const String text = b;
  sendto::choose([text](int ch) {
    ChannelDetails d;
    if (!g_node || !g_node->getChannel(ch, d)) return;
    const uint32_t h = history.add(ConvKey::channel(d.channel.secret), HF_OUT, ST_SENDING, g_node->name(), text.c_str(), app::now());
    g_node->sendChannel(ch, text.c_str(), h);
    nav.toast("ringtone sent");
  }, [text](const uint8_t* pub) {
    if (!g_node) return;
    const uint32_t h = history.add(ConvKey::contact(pub), HF_OUT, ST_SENDING, g_node->name(), text.c_str(), app::now());
    g_node->sendDM(pub, text.c_str(), h);
    nav.toast("ringtone sent");
  });
}
static bool cardDir() {
  if (!sdMount()) { nav.toast("needs an sd card", 2500); return false; }
  if (!SD.exists("/rabbit")) SD.mkdir("/rabbit");
  if (!SD.exists(DIR)) SD.mkdir(DIR);
  return true;
}
static void toCard(uint8_t id) {
  static Tune t;
  static char b[NOTES_MAX * 8 + 40];
  if (!get(id, t) || !format(t, b, sizeof b) || !cardDir()) return;
  String path = String(DIR) + "/";
  for (const char* s = t.name; *s; s++) path += isalnum((unsigned char)*s) ? *s : '-';
  path += ".txt";
  File f = SD.open(path, FILE_WRITE);
  if (!f) { sdWriteFailed("ringtone"); nav.toast("couldn't write to the card"); return; }
  f.println(b);
  f.close();
  nav.toast((String("saved as ") + path.substring(strlen(DIR) + 1)).c_str(), 3000);
}
// A file holds one ringtone a line; lines that aren't one (a heading, a blank) are passed over.
static void readFile(const String& path) {
  File f = SD.open(path);
  if (!f) { nav.toast("couldn't open it"); return; }
  static Tune t;
  static char b[NOTES_MAX * 8 + 100];
  int got = 0;
  const char* why = "no ringtones in that file";
  for (size_t lines = 0; f.available() && lines < 200; lines++) {
    const size_t n = f.readBytesUntil('\n', b, sizeof b - 1);
    b[n] = 0;
    if (!strchr(b, ':')) continue;
    const char* w = parse(b, t);
    if (w) { why = w; continue; }
    if (freeSlot() < 0) { why = "8 of your own is all that fits"; break; }
    if (store(t)) got++;
  }
  f.close();
  if (got) nav.toast((String(got) + (got == 1 ? " ringtone added" : " ringtones added")).c_str(), 2500);
  else nav.toast(why, 3500);
}
static void fromCard() {
  if (!cardDir()) return;
  auto* m = new MenuView("From the SD card");
  File d = SD.open(DIR);
  int n = 0;
  for (File f = d.openNextFile(); f && n < 60; f = d.openNextFile()) {
    String nm = f.name();
    nm = nm.substring(nm.lastIndexOf('/') + 1);
    String low = nm;
    low.toLowerCase();
    if (!f.isDirectory() && nm[0] != '.' && (low.endsWith(".txt") || low.endsWith(".rtttl") || low.endsWith(".rtx"))) {
      const String path = String(DIR) + "/" + nm;
      m->action(nm, [path] { readFile(path); });
      n++;
    }
    f.close();
  }
  if (d) d.close();
  if (!n) {
    m->info("nothing there yet", []() -> String { return String(""); });
    m->info("put files in", []() -> String { return String(DIR); });
    m->info("as", []() -> String { return String(".txt or .rtttl, one to a line"); });
  }
  nav.push(m);
}

// ---- the list --------------------------------------------------------------------------------------
static const char* useName(int u) { static const char* N[] = {"messages", "direct messages", "@mentions"}; return N[u]; }

class RingsView : public View {
public:
  // pick: choosing one for something; `now` says which it has, `set` takes the new one.
  RingsView(const String& title = "Ringtones", const char* none = nullptr, std::function<uint8_t()> now = nullptr, std::function<void(uint8_t)> set = nullptr)
    : _title(title), _none(none ? none : ""), _now(now), _set(set) { build(); }
  ~RingsView() override { hush(); }
  void resume() override { build(); dirty = true; }
  void tick() override {
    if (dimmer.asleep()) return;
    if (_changes != s_changes) { build(); dirty = true; }        // the composer saves as it closes, after this shows again
    const bool on = playingNow();
    if (on != _wasOn || (on && millis() - _at >= 90)) { _wasOn = on; _at = millis(); if (!on) _playing = 0; dirty = true; }
  }
  void draw(Canvas& g) override {
    using namespace burrow::ui;
    const Theme& t = nav.theme();
    screen(g, t, _title.c_str(), _set ? "Pick one" : "RTTTL");
    static Tune u;
    for (int s = 0; s < RR_N && _top + s < (int)_rows.size(); s++) {
      const int i = _top + s, id = _rows[i];
      RingRow r = {};
      char nm[TITLE_MAX + 1];
      if (id == NEW_ONE) { r.make = true; r.name = "Make a new one"; strlcpy(r.detail, "note by note, or from text", sizeof r.detail); }
      else if (id == SETUP) { r.name = "When they play"; strlcpy(r.detail, "for what, for whom, and how", sizeof r.detail); }
      else if (!id) { r.name = _none.c_str(); strlcpy(r.detail, _none[0] == 'S' ? "whatever its kind plays" : "each theme has its own", sizeof r.detail); }
      else {
        get(id, u);
        strlcpy(nm, u.name, sizeof nm);
        r.name = nm;
        r.own = id >= OWN_ID;
        const unsigned long ds = tuneMs(u) / 100;
        snprintf(r.detail, sizeof r.detail, "%s   %d notes   %lu.%lu s", r.own ? "yours" : "built in", u.n, ds / 10, ds % 10);
        r.playing = _wasOn && _playing == id;
        if (!_set) for (int k = USES - 1; k >= 0; k--) if (s_use[k] == id) strlcpy(r.use, k == MESSAGES ? "Messages" : k == DIRECT ? "Direct" : "Mentions", sizeof r.use);
      }
      if (_set && _now() == id) strlcpy(r.use, "Chosen", sizeof r.use);
      ringRow(g, t, s, r, i == _focus, millis(), _set != nullptr);
    }
    drawScrollbar(g, (int)_rows.size(), _top, RR_N, RR_Y, RR_N * RR_H);
    foot(g, t, _set ? pick("Tap to hear and choose", "Center hears and chooses") : pick("Tap to hear   ... for more", "Center: more   Space plays"), burrow::ui::keypad ? "Buzzer" : "Speaker");
  }
  void rotate(int d) override {
    _focus = constrain(_focus + d, 0, (int)_rows.size() - 1);
    follow();
    dirty = true;
  }
  bool roll(int dx, int dy) override { rotate(dy ? dy : dx); return true; }
  void press() override { open(_focus); }
  bool wantsAllKeys() override { return true; }
  void key(char c) override {
    if (c == '\n' || c == '\r') press();
    else if (c == ' ') hearRow(_focus);
    else if (c == 'n' && !_set) make();
  }
  bool touch(const TouchEvent& e) override {
    using namespace burrow::ui;
    if (e.type == TouchEvent::Down) { _drag = 0; return true; }
    if (e.type == TouchEvent::Drag) {
      _drag -= e.dy;
      while (abs(_drag) >= RR_H) { const int s = _drag > 0 ? 1 : -1; _top = constrain(_top + s, 0, max(0, (int)_rows.size() - RR_N)); _drag -= s * RR_H; }
      return true;
    }
    if (e.type != TouchEvent::Tap && e.type != TouchEvent::LongPress) return false;
    const int s = (e.y - RR_Y) / RR_H, i = _top + s;
    if (e.y < RR_Y || s >= RR_N || i >= (int)_rows.size()) return false;
    _focus = i;
    if (e.type == TouchEvent::LongPress || e.x >= 272 || _set || _rows[i] < 0) open(i);
    else hearRow(i);
    dirty = true;
    return true;
  }
private:
  enum { NEW_ONE = -1, SETUP = -2 };
  String _title, _none;
  std::function<uint8_t()> _now;
  std::function<void(uint8_t)> _set;
  std::vector<int16_t> _rows;
  int _focus = 0, _top = 0, _drag = 0, _playing = 0;
  bool _wasOn = false;
  uint8_t _changes = 0;
  uint32_t _at = 0;

  void follow() { if (_focus < _top) _top = _focus; if (_focus >= _top + burrow::ui::RR_N) _top = _focus - burrow::ui::RR_N + 1; }
  void build() {
    load();
    _changes = s_changes;
    _rows.clear();
    if (_set) _rows.push_back(0); else { _rows.push_back(NEW_ONE); _rows.push_back(SETUP); }
    for (int i = 0; s_own && i < OWN; i++) if (s_own[i].id) _rows.push_back(s_own[i].id);
    for (int i = 1; i <= BUILT; i++) _rows.push_back(i);
    _focus = min(_focus, (int)_rows.size() - 1);
    _top = constrain(_top, 0, max(0, (int)_rows.size() - burrow::ui::RR_N));
  }
  void hearRow(int i) {
    const int id = _rows[i];
    if (id <= 0) return;
    if (playingNow() && _playing == id) { hush(); return; }
    static Tune t;
    if (get((uint8_t)id, t) && hear(t)) { _playing = id; _wasOn = true; }
    dirty = true;
  }
  void open(int i) {
    const int id = _rows[i];
    if (_set) { _set((uint8_t)id); hush(); if (id) hearRow(i); dirty = true; return; }
    if (id == NEW_ONE) make();
    else if (id == SETUP) setup();
    else tuneMenu((uint8_t)id);
  }
  static void make() {
    if (freeSlot() < 0) { nav.toast("8 of your own is all that fits: delete one first", 3500); return; }
    nav.push(new ComposerView(0, Tune()));
  }
  static void edit(uint8_t id) {
    static Tune t;
    if (!get(id, t)) return;
    if (id >= OWN_ID) { nav.push(new ComposerView(id, t)); return; }
    if (freeSlot() < 0) { nav.toast("8 of your own is all that fits: delete one first", 3500); return; }
    t.name[0] = 0;                                    // a copy: it gets a name of its own
    nav.push(new ComposerView(0, t));
  }
  static void setUse(int u, uint8_t id) { s_use[u] = id; keepUse(); }
  static void setup() {
    auto* m = new MenuView("When they play");
    for (int u = 0; u < USES; u++)
      m->submenu(useName(u), [u] {
        nav.push(new RingsView(String("For ") + useName(u), "The theme's own", [u] { return exists(s_use[u]) ? s_use[u] : (uint8_t)0; }, [u](uint8_t id) { setUse(u, id); }));
      }, [u]() -> String { return s_use[u] && exists(s_use[u]) ? nameOf(s_use[u]) : String("the theme's own"); });
    m->submenu("one person...", [] { app::pickContact("Ringtone for", [](const uint8_t* pub) { chooseFor(ConvKey::contact(pub)); }); });
#if !INW_M9
    m->value("sound", []() -> String { static const char* N[] = {"old phone", "soft", "music box"}; return String(N[s_voice]); },
             [] { s_voice = (s_voice + 1) % 3; keepUse(); static Tune t; if (get(1, t)) hear(t); });
#endif
    m->submenu("read some from the sd card", fromCard);
    m->info("quiet hours", []() -> String { return String("they stay quiet too"); });
    nav.push(m);
  }
  static void tuneMenu(uint8_t id) {
    auto* m = new MenuView(nameOf(id));
    m->action("play", [id] { static Tune t; if (playingNow()) hush(); else if (get(id, t)) hear(t); });
    m->header("play it for");
    for (int u = 0; u < USES; u++) m->toggle(useName(u), [u, id] { return s_use[u] == id; }, [u, id] { setUse(u, s_use[u] == id ? 0 : id); });
    m->action("one person...", [id] {
      app::pickContact("Ringtone for", [id](const uint8_t* pub) { setChatId(ConvKey::contact(pub), id); nav.toast("they have their own ringtone now"); });
    });
    m->header("the tune");
    m->action(id >= OWN_ID ? "change it" : "make your own from it", [id] { nav.pop(); edit(id); });
    m->action("send it to someone", [id] { send(id); });
    m->action("save it to the sd card", [id] { toCard(id); });
    if (id >= OWN_ID) m->action("delete it", [id] {
      confirm("Delete it?", nameOf(id), [id] {
        const int i = slotOf(id);
        nav.pop();
        if (i < 0) return;
        hush();
        s_own[i] = Own();
        s_changes++;
        char k[8];
        slotKey(i, k);
        Preferences p;
        if (p.begin(NS, false)) { p.remove(k); p.end(); }
        forgetUses(id);
        nav.toast("deleted");
      });
    });
    nav.push(m);
  }
};

void open() { nav.push(new RingsView()); }
void chooseFor(const ConvKey& chat) {
  nav.push(new RingsView("Ringtone", "Same as everyone", [chat] { const uint8_t id = chatId(chat); return exists(id) ? id : (uint8_t)0; }, [chat](uint8_t id) { setChatId(chat, id); }));
}

}  // namespace ringtones
#else
namespace ringtones {
void open() {}
const char* summary() { return ""; }
bool ring(const ConvKey&, Use) { return false; }
bool ringing() { return false; }
void hush() {}
String nameFor(const ConvKey&) { return String(""); }
void chooseFor(const ConvKey&) {}
bool isTune(const char*) { return false; }
void saveFrom(const char*) {}
void forgetChats() {}
}
#endif
