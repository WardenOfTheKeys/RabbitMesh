// ThinkNode M9: no wheel or trackball. The keypad's arrows move the highlight the way
// the T-Deck's ball does (takeXY), Home chooses and wakes the screen (takePress), and
// Time locks and turns the screen off (takeLongPress), standing in for the pager's side
// button. Enter chooses too (main.cpp turns '\n' into a press). keyboard.h reads them.

#pragma once
#include <Arduino.h>
#include "board_pins.h"
#include "keyboard.h"

class Rotary {
public:
  void begin(int, int, int) { pinMode(PIN_BUTTON, INPUT_PULLUP); }

  int8_t takeDetents() {
    int8_t dx, dy;
    takeXY(dx, dy);
    return (int8_t)constrain(dx + dy, -100, 100);
  }
  void takeXY(int8_t& dx, int8_t& dy) {
    int32_t x, y;
    m9kb::takeXY(x, y);
    dx = (int8_t)constrain(_rev ? -x : x, -50, 50);
    dy = (int8_t)constrain(_rev ? -y : y, -50, 50);
  }
  void setSpeed(uint8_t) {}                 // one press is one step
  void setReversed(bool r) { _rev = r; }
  // BOOT (GPIO0) works too: a click chooses and wakes, held it locks, like the T-Deck's
  // trackball click. A way in if the keypad is not answering.
  bool takePress() { poll(); const bool c = _click; _click = false; return m9kb::takeHome() || c; }
  bool takeLongPress() { poll(); const bool l = _long; _long = false; return m9kb::takeTime() || l; }
  bool pressed() const { return _pressed; }

private:
  static constexpr uint32_t DEBOUNCE_MS = 25, LONG_MS = 900;
  void poll() {
    const bool down = digitalRead(PIN_BUTTON) == LOW;
    const uint32_t t = millis();
    if (down != _pressed && t - _at >= DEBOUNCE_MS) {
      _at = t;
      _pressed = down;
      if (!down && !_held) _click = true;
      if (down) _held = false;
    }
    if (_pressed && !_held && t - _at >= LONG_MS) { _held = true; _long = true; }
  }
  bool _rev = false, _pressed = false, _held = false, _click = false, _long = false;
  uint32_t _at = 0;
};
