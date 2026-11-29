// RabbitMesh: the clock from the mesh, and what set the clock (see meshclock.h).
#include "meshclock.h"
#include "app.h"
#include "gps.h"
#include "logstore.h"
#include "netwifi.h"
#include "node.h"
#include "settings.h"
#include "ui.h"
#include "meshclock_core.h"

extern LogStore logs;
extern InwNode* g_node;

namespace meshclock {

using namespace meshclockcore;
static Clock s_clock;
static uint32_t s_checkAt = 0;
static Source s_src = SRC_NONE;
static uint32_t s_srcAt = 0;              // millis() when it was last set or confirmed
static int s_meshNodes = 0;
static bool s_cleanup = false;            // contacts saved with a time ahead of a real one: put right

void heard(const uint8_t* pub, uint32_t ts) {
  if (!pub) return;
  const uint32_t key = (uint32_t)pub[0] | ((uint32_t)pub[1] << 8) | ((uint32_t)pub[2] << 16) | ((uint32_t)pub[3] << 24);
  s_clock.heard(key, ts, millis());
}

void guessed() {
  s_src = SRC_GUESS;
  s_srcAt = millis() | 1;
}

void setBy(uint8_t source) {
  const Source src = (Source)source;
  s_src = src;
  s_srcAt = millis() | 1;
  if (!isGuess(src)) s_cleanup = true;
}

uint8_t source() { return s_src; }

const char* sourceName() {
  switch (s_src) {
    case SRC_GUESS: return "a guess";
    case SRC_MESH: return "the mesh";
    case SRC_PHONE: return "the phone app";
    case SRC_GPS: return "gps";
    case SRC_INTERNET: return "the internet";
    case SRC_HAND: return "by hand";
    default: return "nothing yet";
  }
}

String sourceText() {
  if (!app::timeValid()) return String("not set");
  if (s_src == SRC_GUESS) return String("a guess: waiting for gps, wifi, phone or mesh");
  String s = s_src == SRC_MESH ? String("the mesh (") + s_meshNodes + " nodes)" : String(sourceName());
  if (s_srcAt) {
    const uint32_t m = (millis() - s_srcAt) / 60000;
    s += m < 1 ? String(", just now") : m < 120 ? String(", ") + m + " min ago" : String(", ") + (m / 60) + " h ago";
  }
  return s;
}

void tick() {
  const uint32_t ms = millis();
  if (s_checkAt && ms - s_checkAt < 30000) return;
  s_checkAt = ms | 1;
  // Contacts saved while the clock was ahead carry that time, and MeshCore starts the clock at
  // the newest of them on the next power-on: once a real time is known, they're put right.
  if (s_cleanup && g_node && app::timeValid()) {
    s_cleanup = false;
    const int n = g_node->clampFutureContacts(app::now());
    if (n) logs.add(LOG_INFO, "clock: %d contacts had a time in the future, put right", n);
  }
  if (gps.hasFix() && ui_settings.gpsSetsClock) return;      // the GPS sets it
  if (wifi::connected() && ui_settings.ntpSync) return;      // the internet does
  int agree = 0;
  const uint32_t mesh = s_clock.estimate(ms, &agree);
  const uint32_t now = app::now();
  if (!shouldSet(now, mesh, isGuess(s_src) || !app::timeValid())) return;
  app::setTime(mesh);
  s_meshNodes = agree;
  setBy(SRC_MESH);
  const long off = (long)mesh - (long)now;
  logs.add(LOG_INFO, "clock set from the mesh: %d nodes agree, it was %ld s %s", agree, labs(off), off > 0 ? "behind" : "ahead");
  char msg[48];
  snprintf(msg, sizeof msg, "clock set from the mesh (%d nodes)", agree);
  nav.toast(msg, 3000);
}

}  // namespace meshclock

// From MeshCore (tools/patch_meshcore.py): the start-up clock came from the saved contacts, and
// the phone app's "set device time".
void inwClockGuessed() { meshclock::guessed(); }
bool inwPhoneTime(uint32_t now, uint32_t phone) {
  if (!meshclockcore::phoneMaySet(now, phone)) return false;
  if (now > phone + 60) logs.add(LOG_INFO, "clock: the phone app put it back %lu s", (unsigned long)(now - phone));
  meshclock::setBy(meshclockcore::SRC_PHONE);
  return true;
}
