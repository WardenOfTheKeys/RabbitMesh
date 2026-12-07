#include "hwcheck.h"
#include "app.h"
#include "node.h"
#include "gps.h"
#include "dataio.h"
#include "keyboard.h"
#include "rotary.h"

extern Keyboard keyboard;          // main.cpp
extern const char* radio_chip;     // variants/inw_m9/target.cpp: "LR1110", or "none"
void markUiDirty();                // main.cpp

namespace {

// ---- hardware check ------------------------------------------------------------

enum Dot : uint8_t { OK, WAIT, BAD, INFO };

class HardwareCheckView : public View {
public:
  void draw(Canvas& g) override {
    const Theme& t = nav.theme();
    drawHeader(g, "Hardware check", "live");
    g.setFont(&fonts::Font2);
    int y = L::BODY_Y + 3;
    char b[64];
    auto row = [&](Dot d, const char* label, const char* value) {
      g.fillCircle(9, y + 8, 4, d == OK ? t.green : d == WAIT ? t.amber : d == BAD ? t.red : t.line);
      g.setTextColor(t.dim, t.bg);
      g.drawString(label, 20, y);
      g.setTextColor(d == BAD ? t.red : d == WAIT ? t.amber : t.txt, t.bg);
      g.drawString(value, 90, y);
      y += ROW;
    };

    const int dirs = (_n[0] > 0) + (_n[1] > 0) + (_n[2] > 0) + (_n[3] > 0);
    snprintf(b, sizeof(b), "U%u D%u L%u R%u  home %u", _n[0], _n[1], _n[2], _n[3], _clicks);
    row(dirs == 4 && _clicks ? OK : WAIT, "arrows", dirs || _clicks ? b : "press each arrow, then Home");

    const uint8_t k = keyboard.lastKey();
    if (!keyboard.ok()) row(BAD, "keyboard", "not found");
    else if (!k) row(WAIT, "keyboard", "type any key");
    else {
      if (k >= 0x21 && k < 0x7F) snprintf(b, sizeof(b), "last key  %c  (0x%02X)", k, k);
      else snprintf(b, sizeof(b), "last key  %s  (0x%02X)", k == ' ' ? "space" : k == 0x08 ? "del" : k == 0x0D ? "enter" : "?", k);
      row(OK, "keyboard", b);
    }

    if (radio_chip[0] == 'n') row(BAD, "radio", "not found");
    else {
      if (g_node) snprintf(b, sizeof(b), "%s  %.3f MHz  sf%u", radio_chip, g_node->prefs().freq, g_node->prefs().sf);
      else snprintf(b, sizeof(b), "%s", radio_chip);
      row(OK, "radio", b);
    }

    const GpsFix& f = gps.fix();
    if (!ui_settings.gpsOn) row(INFO, "gps", "off (Settings > GPS)");
    else if (!gps.bytesRead) row(WAIT, "gps", "not heard");
    else if (!gps.goodSentences) { snprintf(b, sizeof(b), "data but garbled, trying %lu baud", (unsigned long)gps.baud()); row(WAIT, "gps", b); }
    else if (gps.hasFix()) { snprintf(b, sizeof(b), "fix, %u satellites", f.satellites); row(OK, "gps", b); }
    else if (gps.heard()) { snprintf(b, sizeof(b), "talking, hears %u sats, no fix yet", gps.heard()); row(WAIT, "gps", b); }
    else row(WAIT, "gps", "talking, hears 0 sats - needs sky");

    const uint16_t mv = app::batteryMv();
    // With USB in, the pin shows the supply whether or not a cell is there: nothing to check.
    if (app::pluggedIn()) { snprintf(b, sizeof(b), "on usb power: unplug to check  %u%%", app::batteryPct()); row(WAIT, "battery", b); }
    else if (mv < 2800) { snprintf(b, sizeof(b), "none? (%u mV)", mv); row(BAD, "battery", b); }
    else { snprintf(b, sizeof(b), "%u mV  %u%%%s", mv, app::batteryPct(), app::charging() ? "  charging" : ""); row(OK, "battery", b); }

    if (sdMounted()) { snprintf(b, sizeof(b), "%llu MB free", (unsigned long long)(sdFreeBytes() / 1048576ULL)); row(OK, "sd card", b); }
    else row(INFO, "sd card", "none in");

    if (ESP.getPsramSize()) {
      snprintf(b, sizeof(b), "psram %u MB  heap %u kB free", (unsigned)(ESP.getPsramSize() >> 20), (unsigned)(ESP.getFreeHeap() / 1024));
      row(OK, "memory", b);
    } else row(BAD, "memory", "no psram");

    const uint8_t o = ui_settings.orient;
    if (!o) row(INFO, "screen", "as built");
    else {
      snprintf(b, sizeof(b), "%s%s%s%s%s", o & 1 ? "flipped " : "", "", "",
               o & 8 ? "keys-rev " : "", o & 16 ? "inverted" : "");
      row(INFO, "screen", b);
    }
  }

  void tick() override {
    if (millis() - _at >= 150) { _at = millis(); dirty = true; }
  }
  void press() override { _clicks++; dirty = true; }
  bool roll(int dx, int dy) override {
    if (dy < 0) _n[0]++;
    if (dy > 0) _n[1]++;
    if (dx < 0) _n[2]++;
    if (dx > 0) _n[3]++;
    dirty = true;
    return true;
  }
  // Letters are for testing the keyboard here, not shortcuts. Del still goes back.
  bool wantsAllKeys() override { return true; }
  void key(char) override { dirty = true; }
  bool coasts() override { return false; }
private:
  static constexpr int ROW = 17;
  uint32_t _at = 0;
  uint16_t _clicks = 0;
  uint16_t _n[4] = {0, 0, 0, 0};          // arrow presses: up, down, left, right
};

}  // namespace

void openHardwareCheck() { nav.push(new HardwareCheckView()); }
void openTouchTest() { openHardwareCheck(); }   // no touchscreen on the M9
