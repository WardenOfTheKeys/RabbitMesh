// RabbitMesh: where things were heard before, and what you said they are (see spots.h).
#include "spots.h"
#include <SD.h>
#include <esp_heap_caps.h>
#include "app.h"
#include "dataio.h"
#include "gps.h"
#include "logstore.h"
#include "regional.h"
#include "spots_core.h"
#include "ui.h"
#include "watch.h"
#include "watch_core.h"

extern LogStore logs;

namespace spots {

using namespace spotcore;

static constexpr int CAP = 256;                  // ~12 KB of PSRAM
static constexpr const char* PATH = "/rabbit/watch/spots.csv";
static constexpr const char* TMP = "/rabbit/watch/spots.tmp";
static Book s_book;
static bool s_read = false;                      // the card's file is in the book: only then may it be written over
static uint32_t s_triedAt = 0, s_savedAt = 0;

static void read() {
  if (s_read || (s_triedAt && millis() - s_triedAt < 60000)) return;
  s_triedAt = millis() | 1;
  if (!sdMount()) return;
  // a save cut off between the two steps leaves only the new file
  if (!SD.exists(PATH) && SD.exists(TMP)) SD.rename(TMP, PATH);
  if (SD.exists(PATH)) {
    File f = SD.open(PATH, FILE_READ);
    if (!f) return;                              // it's there but won't open: try again later, don't lose it
    char l[160];
    size_t n = 0;
    Spot x;
    while (f.available()) {
      const int c = f.read();
      if (c < 0) break;
      if (c == '\n') { l[n] = 0; n = 0; if (fromLine(l, x)) merge(s_book, x); }
      else if (c != '\r' && n + 1 < sizeof l) l[n++] = (char)c;
    }
    f.close();
  }
  s_read = true;
}
static bool book() {
  if (!s_book.s) {
    Spot* m = (Spot*)heap_caps_malloc(CAP * sizeof(Spot), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!m) return false;
    for (int i = 0; i < CAP; i++) m[i] = Spot();
    s_book.s = m; s_book.cap = CAP;
  }
  read();
  return true;
}
static bool write() {
  s_savedAt = millis();
  if (!s_read || !sdMounted()) return false;
  if (!SD.exists("/rabbit")) SD.mkdir("/rabbit");
  if (!SD.exists("/rabbit/watch")) SD.mkdir("/rabbit/watch");
  SD.remove(TMP);
  File f = SD.open(TMP, FILE_WRITE);
  if (!f) { sdWriteFailed("heard-before list"); return false; }
  bool ok = f.println(HEADER) > 0;
  char l[160];
  for (int i = 0; i < s_book.cap && ok; i++) {
    if (!s_book.s[i].used) continue;
    const int n = toLine(s_book.s[i], l, sizeof l);
    ok = f.write((const uint8_t*)l, n) == (size_t)n;
  }
  f.close();
  if (ok) { SD.remove(PATH); ok = SD.rename(TMP, PATH); }
  if (!ok) { sdWriteFailed("heard-before list"); return false; }
  s_book.dirty = false;
  return true;
}
void tick() {
  if (s_book.s && s_book.dirty && millis() - s_savedAt > 60000) { read(); write(); }
}

static bool hereNow(double& la, double& lo) {
  if (!gps.fresh()) return false;
  la = gps.fix().lat; lo = gps.fix().lon;
  return !(la == 0 && lo == 0);
}
static uint32_t dayOf(uint32_t t) { return (uint32_t)(((int64_t)t + (int64_t)regional::offsetMin(t) * 60) / 86400); }

void heard(const uint8_t* mac, bool ble, uint8_t kind) {
  double la, lo;
  if (!app::timeValid() || !hereNow(la, lo) || !book()) return;
  const uint32_t t = app::now();
  s_book.heard(mac, ble, kind, la, lo, t, dayOf(t));
}
uint8_t verdict(const uint8_t* mac, bool ble) {
  if (!book()) return V_NONE;
  const Spot* x = s_book.find(mac, ble);
  return x ? x->verdict : (uint8_t)V_NONE;
}

static void say(const uint8_t* mac, bool ble, uint8_t kind, uint8_t v) {
  if (!book()) return;
  double la = 0, lo = 0;
  const bool fix = hereNow(la, lo), clock = app::timeValid();
  const uint32_t t = clock ? app::now() : 0;
  s_book.say(mac, ble, kind, v, fix && clock, la, lo, t, clock ? dayOf(t) : 0);
  const bool kept = write();
  watch::answered(mac, ble);
  nav.pop();
  if (!kept) nav.toast("noted until you turn it off: no sd card to keep it on", 3500);
  else if (v == V_NONE) nav.toast("your answer is taken back", 2500);
  else if (v == V_NOT) nav.toast("noted: no more alerts for it", 2500);
  else nav.toast(fix && clock ? "noted, and marked on the map here" : "noted. no gps fix, so not where it is", 3000);
}
static void ask(const uint8_t* mac, bool ble, uint8_t kind) {
  struct Id { uint8_t m[6]; } id;
  memcpy(id.m, mac, 6);
  auto* m = new MenuView("Can you see it?");
  m->header("say only what you can see");
  m->action("yes, it's a camera", [id, ble, kind] { say(id.m, ble, kind, V_CAMERA); });
  m->action("it's a sound sensor", [id, ble, kind] { say(id.m, ble, kind, V_SOUND); });
  m->action("not a camera", [id, ble, kind] { say(id.m, ble, kind, V_NOT); });
  if (verdict(mac, ble) != V_NONE) m->action("take back my answer", [id, ble, kind] { say(id.m, ble, kind, V_NONE); });
  nav.push(m);
}

void addRows(MenuView& v, const uint8_t* mac, bool ble, uint8_t kind, bool others) {
  struct Id { uint8_t m[6]; } id;
  memcpy(id.m, mac, 6);
  v.header("is it really one?");
  v.submenu("what is it?", [id, ble, kind] { ask(id.m, ble, kind); }, [id, ble]() -> String { return String(verdictName(verdict(id.m, ble))); });
  v.info("heard here before", [id, ble, others]() -> String {
    char w[64];
    words(w, sizeof w, book() ? s_book.find(id.m, ble) : nullptr, others);
    return String(w);
  });
}

int answers() {
  int n = 0;
  if (book()) for (int i = 0; i < CAP; i++) if (s_book.s[i].used && s_book.s[i].verdict) n++;
  return n;
}
void openAnswers() {
  auto* m = new MenuView("Your answers");
  m->rebuild = [](MenuView& v) {
    int n = 0;
    for (int i = 0; book() && i < CAP; i++) {
      const Spot& x = s_book.s[i];
      if (!x.used || !x.verdict) continue;
      n++;
      struct Id { uint8_t m[6]; } id;
      memcpy(id.m, x.mac, 6);
      const bool ble = x.ble;
      const uint8_t kind = x.kind;
      char t[48];
      snprintf(t, sizeof t, "%s %02x:%02x:%02x", watchcore::kindName(kind), x.mac[3], x.mac[4], x.mac[5]);
      v.submenu(t, [id, ble, kind] { ask(id.m, ble, kind); }, [id, ble]() -> String { return String(verdictName(verdict(id.m, ble))); });
    }
    if (!n) v.info("none yet", []() -> String { return String("open a find, then \"what is it?\""); });
  };
  m->rebuild(*m);
  nav.push(m);
}

void eachConfirmed(void (*fn)(void* ctx, float lat, float lon, bool sound), void* ctx) {
  if (!book()) return;
  for (int i = 0; i < CAP; i++) {
    const Spot& x = s_book.s[i];
    if (x.used && x.place && (x.verdict == V_CAMERA || x.verdict == V_SOUND)) fn(ctx, x.lat, x.lon, x.verdict == V_SOUND);
  }
}

}  // namespace spots
