#pragma once
#include <cstddef>
#include <cstdint>
struct Print { virtual size_t write(const uint8_t*, size_t n) { return n; } virtual size_t write(uint8_t) { return 1; } template <class T> void print(T) {} template <class T> void println(T) {} void println() {} template <class... A> void printf(const char*, A...) {} virtual ~Print() {} };
struct Stream : Print { virtual int available() { return 0; } virtual int read() { return -1; } virtual size_t readBytes(uint8_t*, size_t) { return 0; } };
struct HardwareSerialMock : Stream {};
