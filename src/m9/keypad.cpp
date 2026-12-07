// ThinkNode M9 keypad: the interrupt and the keys shared between keyboard.h (letters,
// Enter, Del) and rotary.h (the arrows, Home and Time).
#include <Arduino.h>
#include "board_pins.h"
#include "keyboard.h"

namespace m9kb {

static volatile bool s_pending = false;
static portMUX_TYPE s_mux = portMUX_INITIALIZER_UNLOCKED;
static int32_t s_dx = 0, s_dy = 0;
static bool s_home = false, s_time = false;

static void IRAM_ATTR onInt() { s_pending = true; }

void attach() {
  pinMode(PIN_KB_INT, INPUT);
  attachInterrupt(digitalPinToInterrupt(PIN_KB_INT), onInt, RISING);
}

bool takePending() {
  portENTER_CRITICAL(&s_mux);
  const bool p = s_pending;
  s_pending = false;
  portEXIT_CRITICAL(&s_mux);
  // A press made in a nap rose while the pin was set to wake on its level (cpu_sleep.cpp),
  // so no edge reached onInt: a line seen going high here counts as one too.
  static bool wasHigh = false;
  const bool high = digitalRead(PIN_KB_INT) == HIGH;
  const bool rose = high && !wasHigh;
  wasHigh = high;
  return p || rose;
}

void arrow(int dx, int dy) { s_dx += dx; s_dy += dy; }
void home() { s_home = true; }
void timeKey() { s_time = true; }
static uint8_t s_fkey = 0;
void fkey(uint8_t code) { s_fkey = code; }
uint8_t takeFkey() { const uint8_t k = s_fkey; s_fkey = 0; return k; }

void takeXY(int32_t& dx, int32_t& dy) { dx = s_dx; dy = s_dy; s_dx = s_dy = 0; }
bool takeHome() { const bool h = s_home; s_home = false; return h; }
bool takeTime() { const bool t = s_time; s_time = false; return t; }

}  // namespace m9kb
