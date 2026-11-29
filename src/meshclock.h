// RabbitMesh: the clock from the mesh (meshclock_core.h), and what set the clock last.
//
// The T-Deck has no clock chip. At power-on MeshCore starts the clock at the newest "last
// changed" time in the saved contacts: a guess (guessed()). node.cpp hands this every advert
// heard; deck::tick checks every 30 s whether at least three nodes agree on a time more than two
// minutes off, and if so sets it: forward, or back too while the clock is still a guess. The
// GPS and the internet win: nothing happens while the GPS has a fix (and sets the clock) or WiFi
// is connected (and syncs it). The phone app's time is taken either way (inwPhoneTime). Once a
// real time is known, contacts saved with a time ahead of it are put right, so the next
// power-on doesn't start from a wrong one.
#pragma once
#include <Arduino.h>

namespace meshclock {
  void heard(const uint8_t* pubKey, uint32_t advertTime);   // from node.cpp, every advert
  void tick();                                             // from deck::tick
  void guessed();                                          // the start-up clock is a guess
  void setBy(uint8_t source);                              // meshclockcore::Source: gps, internet, by hand...
  String sourceText();                                     // Settings > Clock: "gps, 5 min ago"
  uint8_t source();                                        // meshclockcore::Source
}
