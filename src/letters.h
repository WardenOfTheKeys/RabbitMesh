// Where one letter ends and the next begins, in the text being typed. An emoji is several bytes, and
// some are several characters joined (a flag, a skin tone): the cursor and backspace take them whole.
#pragma once
#include <stdint.h>

namespace letters {
inline int start(const char* s, int n) { while (n > 0 && ((uint8_t)s[n] & 0xC0) == 0x80) n--; return n < 0 ? 0 : n; }
inline uint32_t at(const char* s, int n) {
  const uint8_t* p = (const uint8_t*)s + n;
  if (*p < 0xE0 || !p[1] || !p[2]) return *p;
  if (*p < 0xF0) return (*p & 15) << 12 | (p[1] & 63) << 6 | (p[2] & 63);
  return p[3] ? (uint32_t)(*p & 7) << 18 | (p[1] & 63) << 12 | (p[2] & 63) << 6 | (p[3] & 63) : *p;
}
inline bool joiner(uint32_t c) { return c == 0x200D; }
inline bool clings(uint32_t c) { return joiner(c) || (c >= 0xFE00 && c <= 0xFE0F) || (c >= 0x1F3FB && c <= 0x1F3FF); }
// The start of the letter that ends at n.
inline int before(const char* s, int n) {
  if (n <= 0) return 0;
  n = start(s, n - 1);
  while (n > 0 && (clings(at(s, n)) || joiner(at(s, start(s, n - 1))))) n = start(s, n - 1);
  return n;
}
// The end of the letter that starts at n.
inline int after(const char* s, int len, int n) {
  auto step = [&] { for (n++; n < len && ((uint8_t)s[n] & 0xC0) == 0x80; n++) {} };
  if (n >= len) return len;
  step();
  while (n < len && clings(at(s, n))) { const bool j = joiner(at(s, n)); step(); if (j && n < len) step(); }
  return n < len ? n : len;
}
}  // namespace letters
