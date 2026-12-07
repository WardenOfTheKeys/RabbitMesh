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
  void begin(int, int, int) {}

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
  bool takePress() { return m9kb::takeHome(); }
  bool takeLongPress() { return m9kb::takeTime(); }
  bool pressed() const { return false; }

private:
  bool _rev = false;
};
