// RabbitMesh: where possible cameras and sound sensors were heard before, and what you said they are
// (the rules are in spots_core.h). Watch and the Flock hunt both use it. Kept on the SD card in
// /rabbit/watch/spots.csv, and nowhere else: it's never sent.
#pragma once
#include <Arduino.h>

class MenuView;

namespace spots {
  void tick();                                            // from deck::tick: saves what's new to the card
  // Heard now: noted against where you are and today's date. Only for addresses that last
  // (spotcore::keepsAddress); with no GPS fix or clock it does nothing.
  void heard(const uint8_t* mac, bool ble, uint8_t kind);
  uint8_t verdict(const uint8_t* mac, bool ble);          // spotcore::Verdict: what you said it is
  // Two rows for a find's page: "what is it?" (your answer) and "heard here before". others: gear of
  // this make is in homes and laptops too.
  void addRows(MenuView& v, const uint8_t* mac, bool ble, uint8_t kind, bool others);
  int answers();                                          // how many you've said something about
  void openAnswers();                                     // them, to look at or take back
  // For the map: the cameras and sound sensors you've confirmed.
  void eachConfirmed(void (*fn)(void* ctx, float lat, float lon, bool sound), void* ctx);
}
