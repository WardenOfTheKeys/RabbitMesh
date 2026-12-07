// The ThinkNode M9 has no I/O expander. Two of the pager's rails are plain pins here:
// the screen's supply (VEXT, on when LOW), switched on in begin(), and the GPS enable,
// whose polarity depends on the board revision - on when LOW on v1 boards (keypad at
// 0x6C), HIGH on v2 (0x6D), per Meshtastic's M9 variant. The pager's other rails have
// nothing to switch here.

#pragma once
#include <Arduino.h>
#include <Wire.h>
#include "board_pins.h"

class IoExpander {
public:
    bool begin(TwoWire& w = Wire, uint8_t = 0) {
        ::pinMode(PIN_VEXT, OUTPUT);
        ::digitalWrite(PIN_VEXT, LOW);
        // Which board: the keypad answers at 0x6D on v2. Asked again until it is up.
        for (int i = 0; i < 20 && !_ver; i++) {
            w.beginTransmission(ADDR_M9_KB_V2);
            if (w.endTransmission() == 0) { _ver = 2; break; }
            w.beginTransmission(ADDR_M9_KB_V1);
            if (w.endTransmission() == 0) { _ver = 1; break; }
            delay(25);
        }
        ::pinMode(PIN_GPS_WAKE, OUTPUT);
        ::digitalWrite(PIN_GPS_WAKE, HIGH);           // the AG3352's idle line rests high
        ::pinMode(PIN_GPS_RESET, OUTPUT);
        ::digitalWrite(PIN_GPS_RESET, LOW);           // reset is HIGH (MeshCore's M9 variant): held out of it, not left floating
        ::pinMode(PIN_GPS_EN, OUTPUT);
        _gps(true);
        Serial.printf("[m9] board v%u (GPS on when %s)\n", _ver ? _ver : 2, _ver == 1 ? "LOW" : "HIGH");
        delay(50);
        return true;
    }
    bool ok() const { return true; }
    uint8_t version() const { return _ver; }
    void pinMode(uint8_t, uint8_t) {}
    void digitalWrite(uint8_t pin, uint8_t level) { if (pin == EXP_GPS_EN) _gps(level != LOW); }
    bool regs(uint8_t*, uint8_t*) { return false; }
    int  digitalRead(uint8_t) { return -1; }
    void enableRail(uint8_t pin, uint16_t settle = 10) { if (pin == EXP_GPS_EN) { _gps(true); delay(settle); } }

private:
    void _gps(bool on) {
        const bool activeHigh = _ver != 1;            // not found: v2, the board on sale now
        ::digitalWrite(PIN_GPS_EN, on == activeHigh ? HIGH : LOW);
    }
    uint8_t _ver = 0;
};
