// Just enough of Arduino to run MeshCore's own code on a computer (test/meshcore_chat_test.cpp).
#pragma once
#include <cstdint>
#include <cmath>
#include <cstring>
#include <cstdlib>
#include <cstdio>
#include <string>
#include <algorithm>
#include "Stream.h"
using std::min; using std::max;
typedef uint8_t byte;
#define constrain(a, lo, hi) ((a) < (lo) ? (lo) : (a) > (hi) ? (hi) : (a))
#define F(s) s
inline uint32_t g_ms = 1000;
inline uint32_t millis() { return g_ms; }
inline uint32_t micros() { return g_ms * 1000; }
inline void delay(int ms) { g_ms += ms; }
inline char* ltoa(long v, char* s, int) { sprintf(s, "%ld", v); return s; }
inline char* itoa(int v, char* s, int) { sprintf(s, "%d", v); return s; }
inline HardwareSerialMock Serial;
