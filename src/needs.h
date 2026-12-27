// RabbitMesh: what a tool needs, and whether it has it right now, as one line for its menu or
// live page: "needs: gps ok, sd card ok, wifi off NO". So nobody wonders why a tool is waiting.
#pragma once
#include <Arduino.h>
#include "gps.h"
#include "app.h"      // the gps object
#include "dataio.h"
#include "netwifi.h"

namespace needs {

enum : uint8_t { GPS = 1, SD_CARD = 2, WIFI_OFF = 4, WIFI_ON = 8 };

// The card, checked at most every 5 s: a missing card isn't re-mounted every frame.
inline bool sdOk() {
  static uint32_t at = 0;
  static bool ok = false;
  if (!at || millis() - at > 5000) { at = millis() | 1; ok = sdMount(); }
  return ok;
}
// Why there's no card, in a few words. A card that's in but can't be read is nearly always
// exFAT (what cards over 32 GB come as) or a Mac's partition scheme: the T-Deck reads FAT32.
inline const char* sdShort() { return sdState() == SD_UNREADABLE ? "sd card not FAT32" : "no sd card"; }
inline bool gpsOk() { return gps.fresh() && !(gps.fix().lat == 0 && gps.fix().lon == 0); }
// While there's no fix: what the GPS hears, so "no fix" doesn't look like "no GPS". Satellites
// counted on the GPS page are the ones it hears; a fix needs a few of them strong enough.
inline String gpsWait() {
  const uint8_t n = gps.heard(), sig = gps.bestSignal();
  if (!n) return String("hearing no satellites: go outside");
  return String("hearing ") + n + " sats, best " + sig + (sig >= 35 ? " - strong, should fix soon" : " - too weak for a fix: open sky helps");
}

inline String line(uint8_t what) {
  String s = "needs:";
  bool first = true;
  auto add = [&](const char* name, bool ok) {
    s += first ? " " : ", ";
    first = false;
    s += name;
    s += ok ? " ok" : " NO";
  };
  if (what & GPS) { add("gps fix", gpsOk()); if (!gpsOk()) s += String(" (") + gpsWait() + ")"; }
  if (what & SD_CARD) {
    add("sd card", sdOk());
    if (!sdOk() && sdState() == SD_UNREADABLE) s += " (not FAT32: Deck > SD card can format it)";
  }
  if (what & WIFI_OFF) add("wifi off", !wifi::enabled());
  if (what & WIFI_ON) add("wifi", wifi::connected());
  return s;
}
// Only what's missing, in few words, for a warning bar one line wide (the full line() above
// doesn't fit 320 px once the GPS is hearing satellites). Empty when everything is there.
inline String missing(uint8_t what) {
  String s;
  auto add = [&](const String& m) { if (s.length()) s += ", "; s += m; };
  // the short ones first, so a cut only ever takes the end of the gps detail
  if ((what & SD_CARD) && !sdOk()) add(sdShort());
  if ((what & GPS) && !gpsOk()) {
    const uint8_t n = gps.heard();
    add(!n ? String("no gps fix: no sats heard, go outside")
           : String("no gps fix: ") + n + " sats" + (gps.bestSignal() >= 35 ? ", fixing soon" : " too weak, open sky helps"));
  }
  if ((what & WIFI_OFF) && wifi::enabled()) add("wifi must be off");
  if ((what & WIFI_ON) && !wifi::connected()) add("no wifi");
  return s;
}
// For a menu row already labelled "needs": what's missing, shortest first, or that it's all there.
inline String row(uint8_t what) {
  const String m = missing(what);
  return m.length() ? m : line(what).substring(7);   // without its own "needs: "
}
// True when everything listed is there.
inline bool met(uint8_t what) {
  return (!(what & GPS) || gpsOk()) && (!(what & SD_CARD) || sdOk()) && (!(what & WIFI_OFF) || !wifi::enabled()) &&
         (!(what & WIFI_ON) || wifi::connected());
}

}  // namespace needs
