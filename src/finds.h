// RabbitMesh: what a drive found, on the device itself. Reads a WiFi + BT wardrive log (a WiGLE
// CSV on the SD card) and lists every network and Bluetooth device in it, one per address,
// strongest first: all WiFi, the open networks only, or Bluetooth; press one for everything the
// log knows about it. For a card that doesn't come out (the ThinkNode M9's), or a look before
// you upload. The parsing is finds_core.h.
#pragma once
#include <Arduino.h>
#include "finds_core.h"

namespace finds {
  // Opens the list for a log on the SD card; title is the page's header.
  void open(const char* path, const char* title = "What was found");
  // Opens the list for a table already in memory (the wardrive's live session: works with no
  // GPS fix and no SD card). Toasts and does nothing if the table is empty or null.
  // from, to: only the entries added in that stretch (a drive's own).
  void open(const findscore::Finds* table, const char* title = "What was found", uint32_t from = 0, uint32_t to = UINT32_MAX);
}
