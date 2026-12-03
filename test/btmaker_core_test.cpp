// Host test for src/btmaker_core.h.
#include "../src/btmaker_core.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>

int main() {
  using namespace btmaker;
  for (size_t i = 1; i < COUNT; i++) assert(MAKERS[i - 1].id < MAKERS[i].id);    // sorted, no repeats
  for (size_t i = 0; i < COUNT; i++) { assert(find(MAKERS[i].id) == &MAKERS[i]); assert(strlen(MAKERS[i].name) <= 14); }
  assert(find(0x004C) && !strcmp(find(0x004C)->name, "Apple"));
  assert(find(0x0075) && !strcmp(find(0x0075)->name, "Samsung"));
  assert(!find(0x0001) && !find(-1) && !find(0x10000) && !find(0xFFFF));
  char b[40];
  describe(b, sizeof b, "Pixel 8", 0x00E0); assert(!strcmp(b, "Pixel 8"));          // its own name wins
  describe(b, sizeof b, "", 0x004C); assert(!strcmp(b, "Apple, no name"));
  describe(b, sizeof b, nullptr, 0x0059); assert(!strcmp(b, "Nordic chip, no name"));
  describe(b, sizeof b, "", 0x1157); assert(!strcmp(b, "maker id 1157, no name"));
  describe(b, sizeof b, "", -1); assert(!strcmp(b, "no name or maker sent"));
  describe(b, sizeof b, "", 0x004C, true); assert(!strcmp(b, "Apple"));
  describe(b, sizeof b, "", 0x02E5, true); assert(!strcmp(b, "Espressif chip"));
  describe(b, sizeof b, "", 0x1157, true); assert(!strcmp(b, "maker 1157"));
  describe(b, sizeof b, "", -1, true); assert(!strcmp(b, "no name"));
  printf("all btmaker_core tests passed\n");
  return 0;
}
