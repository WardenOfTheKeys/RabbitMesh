// RabbitMesh holiday themes by date (see holiday.h).
#include "holiday.h"
#include <Preferences.h>
#include "app.h"
#include "regional.h"
#include "themes.h"
#include "holiday_core.h"

namespace holiday {

using namespace holidaycore;

static bool s_loaded = false, s_auto = true;
static uint32_t s_dismissed = 0;        // the season (seasonKey) the owner picked their own theme in
static int s_shown = -1;
static uint8_t s_today = H_NONE;
static uint32_t s_key = 0, s_checkAt = 0;
static bool s_clockOK = false;
static uint8_t s_bm = 0, s_bd = 0;      // the owner's birthday, month and day (0: not set)

static void load() {
  if (s_loaded) return;
  s_loaded = true;
  Preferences p;
  if (!p.begin("rm-hol", true)) return;
  s_auto = p.getBool("auto", true);
  s_dismissed = p.getUInt("dis", 0);
  s_bm = p.getUChar("bm", 0);
  s_bd = p.getUChar("bd", 0);
  p.end();
}
static void save() {
  Preferences p;
  if (!p.begin("rm-hol", false)) return;
  p.putBool("auto", s_auto);
  p.putUInt("dis", s_dismissed);
  p.putUChar("bm", s_bm);
  p.putUChar("bd", s_bd);
  p.end();
}

static void decide(bool force) {
  int want = -1;
  if (s_auto && s_today != H_NONE && s_key != s_dismissed) want = HOLIDAY_THEME[s_today];
  if (want != s_shown || force) {
    s_shown = want;
    app::applyTheme();
  }
}

void tick() {
  load();
  // Recheck immediately when sync starts or is lost. Otherwise keep the 30 s cadence.
  const bool valid = app::timeValid();
  const uint32_t nowMs = millis();
  if (s_checkAt && valid == s_clockOK && nowMs - s_checkAt < 30000) return;
  s_checkAt = nowMs;
  s_clockOK = valid;
  uint8_t today = H_NONE;
  uint32_t key = 0;
  bool bday = false;
  if (valid) {
    const time_t t = (time_t)app::now() + regional::offsetMin(app::now()) * 60;   // the local date
    struct tm tm;
    gmtime_r(&t, &tm);
    today = holidayOn(tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday);
    key = seasonKey(tm.tm_year + 1900, tm.tm_mon + 1, today);
    bday = birthdayOn(s_bm, s_bd, tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday);
  }
  birthdayToday() = bday;
  s_today = today;
  s_key = key;
  decide(false);
}

int shownId() { return s_shown; }
bool autoOn() { load(); return s_auto; }
void setAuto(bool on) { load(); s_auto = on; save(); decide(false); }
const char* current() { return holidayName(s_today); }
void birthday(uint8_t& m, uint8_t& d) { load(); m = s_bm; d = s_bd; }
void setBirthday(uint8_t m, uint8_t d) {
  load(); s_bm = m; s_bd = d; save();
  s_checkAt = 0;                          // check the date again now
  tick();
}

void picked(uint8_t themeId) {
  load();
  if (s_shown >= 0 && themeId != s_shown) {   // their choice wins until this holiday is over
    s_dismissed = s_key;
    save();
    s_shown = -1;
  }
}

}  // namespace holiday
