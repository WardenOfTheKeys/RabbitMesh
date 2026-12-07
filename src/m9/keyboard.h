// ThinkNode M9 keypad: an STC8H controller on I2C (0x6C on v1 boards, 0x6D on v2)
// that hands over one key code per press and raises PIN_KB_INT when one is waiting.
// The protocol is Meshtastic's STC8HKeyboard driver (GPL-3.0), which runs on real
// M9s: write the register 0x01, read one byte, every 25 ms; 0x03 sets the long-press time.
//
// Letters, digits, space, Enter and Del come out here as on the T-Deck. The arrows,
// Home and Time go to rotary.h (moving, choosing, locking) through m9kb.
// Every code seen is printed to the USB log ("[kb] 0x..") so a first run shows
// what the keys send.

#pragma once
#include <Arduino.h>
#include <Wire.h>
#include "board_pins.h"

enum : uint8_t {
    KEY_IDX_BACKSPACE = 29,
    KEY_IDX_NONE      = 0xFF,
};

struct KeyEvent {
    bool    pressed;
    uint8_t index;
    char    ch;
};

namespace m9kb {
void attach();
bool takePending();
void arrow(int dx, int dy);
void home();
void timeKey();
void fkey(uint8_t code);
uint8_t takeFkey();
void takeXY(int32_t& dx, int32_t& dy);
bool takeHome();
bool takeTime();
}

class Keyboard {
public:
    // Key codes (Meshtastic STC8HKeyboard.cpp).
    enum : uint8_t {
        K_MUTE = 0x81, K_HOME = 0x82, K_TIME = 0x83 /* chat */, K_GPS = 0x84 /* location */, K_FM = 0x85 /* map */, K_FM_LONG = 0x86 /* back */,
        K_PRESET = 0x87, K_INVALID = 0x88, K_DEL_LONG = 0x89,
        K_LEFT = 0xB4, K_UP = 0xB5, K_DOWN = 0xB6, K_RIGHT = 0xB7,
    };

    bool begin(TwoWire& w = Wire) {
        _w = &w;
        // The keypad's controller runs from the battery on its own and may still be starting,
        // or asleep (Meshtastic sends it to sleep, register 0x06 = 1, when it powers down): up to 2 s.
        for (int i = 0; i < 80 && !_addr; i++) {
            if (_present(ADDR_M9_KB_V2)) _addr = ADDR_M9_KB_V2;
            else if (_present(ADDR_M9_KB_V1)) _addr = ADDR_M9_KB_V1;
            else delay(25);
        }
        if (!_addr) { Serial.println("[kb] keypad not found at 0x6C or 0x6D"); return false; }
        _w->beginTransmission(_addr);                 // awake (Meshtastic's sleep is 1 in this register)
        _w->write(0x06);
        _w->write(0x00);
        _w->endTransmission();
        const uint16_t ms = 700;                      // long-press time, as Meshtastic sets it
        _w->beginTransmission(_addr);
        _w->write(0x03);
        _w->write((uint8_t)(ms >> 8));
        _w->write((uint8_t)ms);
        _w->endTransmission();
        m9kb::attach();
        Serial.printf("[kb] keypad v%u at 0x%02X\n", version(), _addr);
        _ok = true;
        return true;
    }

    // 1 or 2: the board's revision, which also sets the GPS enable's polarity.
    uint8_t version() const { return _addr == ADDR_M9_KB_V2 ? 2 : _addr == ADDR_M9_KB_V1 ? 1 : 0; }

    bool read(KeyEvent& ev) {
        if (!_ok) return false;
        // Read on a timer, as Meshtastic does (its runOnce): on a v1 board the interrupt
        // line never moved (seen on the owner's M9, 2026-12-07). The interrupt, where it
        // works, only gets a key read sooner. 0 and 0x88 mean no key.
        const bool signalled = m9kb::takePending();
        const uint32_t now = millis();
        if (!signalled && now - _polledAt < POLL_MS) return false;
        _polledAt = now;
        if (signalled) _ints++;
        _w->beginTransmission(_addr);
        _w->write(0x01);
        uint8_t c = 0;
        if (_w->endTransmission(false) == 0 && _w->requestFrom(_addr, (uint8_t)1) == 1) c = (uint8_t)_w->read();
        if (!c || c == K_INVALID) { if (signalled) _empty++; return false; }
        _last = c;
        _count++;
        Serial.printf("[kb] 0x%02X\n", c);
        ev.pressed = true;
        ev.index = KEY_IDX_NONE;
        ev.ch = 0;
        switch (c) {
            case 0x08: case K_DEL_LONG: ev.index = KEY_IDX_BACKSPACE; break;
            case 0x0D: case 0x0A: ev.ch = '\n'; break;
            case K_UP:    m9kb::arrow(0, -1); break;
            case K_DOWN:  m9kb::arrow(0, 1); break;
            case K_LEFT:  m9kb::arrow(-1, 0); break;
            case K_RIGHT: m9kb::arrow(1, 0); break;
            // The round keys beside the pad, codes read off the owner's M9 (2026-12-07):
            // home 0x82, chat 0x83, location 0x84, map 0x85, back 0x86; the list key is
            // 0x81 or 0x87. main.cpp gives them their jobs.
            case 0x81: case K_HOME: case K_TIME: case K_GPS: case K_FM: case K_FM_LONG: case K_PRESET:
                m9kb::fkey(c); break;
            default:      if (c >= 0x20 && c < 0x7F) ev.ch = (char)c; break;
        }
        return true;
    }

    uint8_t lastKey() const { return _last; }
    uint32_t count() const { return _count; }
    uint32_t ints() const { return _ints; }           // key interrupts seen
    uint32_t empty() const { return _empty; }         // of those, read back as no key
    uint8_t address() const { return _addr; }         // codes read so far: the test build shows each one
    bool symbolHeld() const { return false; }
    bool capsOn() const { return false; }
    bool ok() const { return _ok; }

    // One LED under the keys: dimmed by PWM.
    void setBacklight(uint8_t duty) {
        if (!_blOn) { ledcSetup(BL_CHANNEL, 20000, 8); ledcAttachPin(PIN_KB_BL, BL_CHANNEL); _blOn = true; }
        ledcWrite(BL_CHANNEL, duty);
    }

private:
    // LEDC channels go in pairs on one timer (n/2). 5 shared the buzzer's (4), whose every
    // note retuned it. 7 shares the screen backlight's (6) at the same 20 kHz, 8 bits.
    static constexpr uint8_t BL_CHANNEL = 7;
    static constexpr uint32_t POLL_MS = 25;
    bool _present(uint8_t a) {
        _w->beginTransmission(a);
        return _w->endTransmission() == 0;
    }

    TwoWire* _w = nullptr;
    uint8_t  _addr = 0;
    bool     _ok = false, _blOn = false;
    uint8_t  _last = 0;
    uint32_t _count = 0, _ints = 0, _empty = 0, _polledAt = 0;
};
