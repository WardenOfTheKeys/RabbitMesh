// The Bunny signal's phrase (bunny.h): is the secret phrase in this message? Capitals, spacing and
// punctuation don't matter; whole words do. Pure logic: test/ring_core_test.cpp runs it.
#pragma once
#include <stddef.h>
#include <string.h>

namespace bunnycore {

constexpr size_t PHRASE_MAX = 40;
constexpr int LETTERS_MIN = 6;            // shorter, and an ordinary message would set it off

// Lower case, each run of anything else one space, with a space at both ends. Bytes above ASCII
// (accents, emoji) are kept, so a phrase can hold them.
inline void plain(const char* in, char* out, size_t cap) {
  size_t n = 0;
  if (cap < 3) { if (cap) out[0] = 0; return; }
  out[n++] = ' ';
  for (; *in && n < cap - 2; in++) {
    unsigned char c = (unsigned char)*in;
    if (c == '\'') continue;              // "don't" and "dont" are the same word
    if (c >= 'A' && c <= 'Z') c = (unsigned char)(c + 32);
    const bool word = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c >= 0x80;
    if (word) out[n++] = (char)c;
    else if (out[n - 1] != ' ') out[n++] = ' ';
  }
  if (out[n - 1] != ' ') out[n++] = ' ';
  out[n] = 0;
}
inline int letters(const char* phrase) {
  char p[PHRASE_MAX + 4];
  plain(phrase, p, sizeof p);
  int n = 0;
  for (const char* s = p; *s; s++) n += *s != ' ';
  return n;
}
inline bool good(const char* phrase) { return letters(phrase) >= LETTERS_MIN; }
inline bool heard(const char* phrase, const char* message) {
  if (!good(phrase)) return false;
  char p[PHRASE_MAX + 4], m[260];
  plain(phrase, p, sizeof p);
  plain(message, m, sizeof m);
  return strstr(m, p) != nullptr;
}

}  // namespace bunnycore
