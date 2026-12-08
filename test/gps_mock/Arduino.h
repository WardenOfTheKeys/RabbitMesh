// Just enough of Arduino for src/gps.h on the host (test/gps_parse_test.cpp): a serial port fed from a string.
#pragma once
#include <cstdint>
#include <cmath>
#include <cstring>
#include <cstdlib>
#include <cctype>
#include <cstdio>
#include <string>
#include <algorithm>
using std::min; using std::max;
#define INPUT 0
#define SERIAL_8N1 0
inline uint32_t g_ms = 1000;
inline uint32_t millis() { return g_ms; }
inline void pinMode(int, int) {}
inline void delay(int) {}
struct HardwareSerial {
  std::string buf;
  void setRxBufferSize(size_t) {}
  void begin(uint32_t, int, int, int) {}
  void end() {}
  void updateBaudRate(uint32_t) {}
  int available() { return (int)buf.size(); }
  size_t read(uint8_t* b, size_t n) { n = std::min(n, buf.size()); memcpy(b, buf.data(), n); buf.erase(0, n); return n; }
  size_t write(const uint8_t*, size_t n) { return n; }
  void flush() {}
};
inline HardwareSerial Serial1;
