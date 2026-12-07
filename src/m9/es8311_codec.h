// ThinkNode M9 sound: a plain piezo buzzer on GPIO9, no amplifier and no I2S. It keeps
// the name and interface of the pager's ES8311 driver so the jingle player works
// unchanged: each chunk of samples it is given is turned back into a pitch (the time
// between rising zero crossings) and played as a square wave on the pin, for as long
// as the chunk lasts. Chords and the bell's overtones come out as their main note.

#pragma once
#include <Arduino.h>
#include <Wire.h>
#include "board_pins.h"

class Es8311 {
public:
  static constexpr uint32_t SAMPLE_RATE = 16000;
  static constexpr uint32_t QUEUE_MS = 16;          // nothing is queued: write() takes as long as its sound

  bool begin(TwoWire& = Wire) { _ok = true; return true; }
  bool ok() const { return _ok; }

  bool start() {
    if (!_ok) return false;
    ledcSetup(CHANNEL, 2000, 10);
    ledcAttachPin(PIN_BUZZER, CHANNEL);
    ledcWrite(CHANNEL, 0);
    _hz = 0;
    _due = micros();
    _lastCross = -1;
    _n = 0;
    return true;
  }

  void stop() {
    ledcWrite(CHANNEL, 0);
    ledcDetachPin(PIN_BUZZER);
    pinMode(PIN_BUZZER, OUTPUT);
    digitalWrite(PIN_BUZZER, LOW);
    _hz = 0;
  }

  void setMute(bool m) { _muted = m; }
  void setVolumePercent(uint8_t pct) { _vol = pct > 100 ? 100 : pct; }
  uint8_t reg(uint8_t) { return 0; }

  void write(const int16_t* mono, size_t n) {
    // The pitch: the average spacing of rising zero crossings in this chunk.
    int32_t peak = 0, sum = 0, periods = 0;
    for (size_t i = 0; i < n; i++, _n++) {
      const int16_t v = mono[i];
      if (abs(v) > peak) peak = abs(v);
      if (_prev < 0 && v >= 0) {
        if (_lastCross >= 0 && _n - _lastCross > 4) { sum += (int32_t)(_n - _lastCross); periods++; }
        _lastCross = _n;
      }
      _prev = v;
    }
    const uint32_t hz = (!_muted && _vol && peak > 1500 && periods) ? (uint32_t)((uint64_t)SAMPLE_RATE * periods / sum) : 0;
    if (!hz) { if (_hz) ledcWrite(CHANNEL, 0); _hz = 0; }
    else {
      if (!_hz || hz * 100 > _hz * 103 || hz * 103 < _hz * 100) { ledcWriteTone(CHANNEL, hz); _hz = hz; }
      // Louder is a wider pulse, up to the half that a piezo is loudest at.
      ledcWrite(CHANNEL, (uint32_t)(20 + 492UL * _vol / 100) * min<int32_t>(peak, 22000) / 22000);
    }
    // Take as long as the sound would have: the player paces itself on that.
    _due += (uint32_t)((uint64_t)n * 1000000ULL / SAMPLE_RATE);
    int32_t wait = (int32_t)(_due - micros());
    if (wait < -50000) { _due = micros(); wait = 0; }      // fell behind (a flash write): start the clock again
    if (wait > 0) delay((wait + 999) / 1000);
  }

private:
  static constexpr uint8_t CHANNEL = 4;
  bool     _ok = false, _muted = true;
  uint8_t  _vol = 60;
  uint32_t _hz = 0, _due = 0;
  int16_t  _prev = 0;
  int64_t  _lastCross = -1, _n = 0;
};
