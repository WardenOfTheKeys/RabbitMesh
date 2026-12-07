// ThinkNode M9 clock: a PCF8563 at 0x51 on the second I2C bus (SDA 7, SCL 6), kept
// running by the battery. Same interface as the pager's PCF85063 driver.
// Registers (NXP datasheet): 0x02 seconds (bit 7: the clock stopped, time not to be
// trusted), 0x03 minutes, 0x04 hours, 0x05 day, 0x06 weekday, 0x07 month (bit 7:
// century), 0x08 year, all BCD.

#pragma once
#include <Arduino.h>
#include <Wire.h>
#include "board_pins.h"

struct RtcTime {
    uint16_t year = 0;
    uint8_t  month = 0, day = 0, hour = 0, minute = 0, second = 0;
};

class Rtc {
public:
    // The argument is the pager's bus; this clock is on the second one, started here.
    bool begin(TwoWire& = Wire) {
        _w = &Wire1;
        _w->begin(PIN_I2C1_SDA, PIN_I2C1_SCL);
        _w->beginTransmission(ADDR_PCF8563);
        _ok = _w->endTransmission() == 0;
        if (_ok) { _wr(0x00, 0x00); _wr(0x01, 0x00); }   // running, no alarms or timer interrupts
        Serial.printf("[rtc] pcf8563 %s\n", _ok ? "found" : "not found");
        return _ok;
    }
    bool ok() const { return _ok; }
    bool valid() const { return _ok && _valid; }

    bool read(RtcTime& t) {
        if (!_ok) return false;
        uint8_t r[7];
        _w->beginTransmission(ADDR_PCF8563);
        _w->write(0x02);
        if (_w->endTransmission(false) != 0 || _w->requestFrom((uint8_t)ADDR_PCF8563, (uint8_t)7) != 7) return false;
        for (auto& b : r) b = _w->read();
        _valid = !(r[0] & 0x80);
        t.second = _bcd(r[0] & 0x7F);
        t.minute = _bcd(r[1] & 0x7F);
        t.hour   = _bcd(r[2] & 0x3F);
        t.day    = _bcd(r[3] & 0x3F);
        t.month  = _bcd(r[5] & 0x1F);
        t.year   = 2000 + _bcd(r[6]);
        return _valid;
    }

    bool set(const RtcTime& t) {
        if (!_ok) return false;
        _w->beginTransmission(ADDR_PCF8563);
        _w->write(0x02);
        _w->write(_tobcd(t.second));
        _w->write(_tobcd(t.minute));
        _w->write(_tobcd(t.hour));
        _w->write(_tobcd(t.day));
        _w->write(0);                                  // weekday: not used
        _w->write(_tobcd(t.month));
        _w->write(_tobcd((uint8_t)(t.year % 100)));
        _valid = _w->endTransmission() == 0;
        return _valid;
    }

private:
    static uint8_t _bcd(uint8_t b) { return (b >> 4) * 10 + (b & 0x0F); }
    static uint8_t _tobcd(uint8_t v) { return (uint8_t)((v / 10) << 4 | (v % 10)); }
    void _wr(uint8_t reg, uint8_t v) { _w->beginTransmission(ADDR_PCF8563); _w->write(reg); _w->write(v); _w->endTransmission(); }

    TwoWire* _w = nullptr;
    bool _ok = false, _valid = false;
};
