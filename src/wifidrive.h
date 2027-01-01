// RabbitMesh WiFi + Bluetooth wardrive: classic wardriving with the T-Deck's own ESP32 radio,
// alongside the mesh. While it runs it scans WiFi access points (every 8 s) and Bluetooth LE
// devices (a 3 s listen every 10 s). Everything it hears is counted and kept on the device, so
// "what was found" lists it whether or not there's a GPS fix. Each sighting that has a position
// is also written to a WiGLE CSV on the SD card (/rabbit/wigle/wigle-<date>-<time>.csv) that
// uploads to wigle.net as it is; without a fix it's still seen and listed, just not written to
// that upload file (WiGLE needs a position for every row).
//
// A transmitter is logged when first seen, and again only after a minute AND 50 m of travel
// (another vantage point for WiGLE to place it with; parked, it isn't logged over and over).
//
// RabbitMesh never talks to WiGLE: no API calls, no login, no automatic upload. It writes the
// file (WiGLE's published CSV 1.6 format); the owner uploads it at wigle.net if they choose. The live page counts unique networks, open
// ones and BLE devices, and shows the latest few.
//
// The WiFi radio is the firmware's own (netwifi.h, for updates and the clock): if its WiFi is
// off, the wardrive brings the radio up just to scan and turns it off again after; if it's on
// and joining a network, a scan can't start, so it tries again a couple of seconds later. BLE
// scans beside MeshCore's Bluetooth link to the phone app, passively (it only listens), waking
// the Bluetooth stack first if it was parked with Bluetooth off (ble_up.h).
#pragma once
#include <Arduino.h>
#include "finds_core.h"

namespace wifidrive {
  void tick();                 // from deck::tick
  bool running();
  uint32_t wifiCount();        // unique heard this run (the last one, once stopped)
  uint32_t bleCount();
  // Everything heard this run (one entry per address, strongest kept), fix or not, for "what was
  // found". Lives until the next run starts; nullptr if nothing's been heard or there's no room.
  const findscore::Finds* sessionFinds();
  uint32_t runId();            // which run that is: a new one starts the table over
  bool bluetoothListening();   // its Bluetooth scans are on, and really coming back
  void openMenu();
  // For Drive mode (drive.cpp).
  void setRunning(bool on);
  // The fox hunt borrows the radios to follow one network or device: scanning pauses meanwhile
  // (counts and the log stay as they are) and picks up again after.
  void setPaused(bool on);
  bool paused();
  void fastBluetooth(bool on);  // a skimmer check (Watch): Bluetooth scans back to back
  // What it has seen lately (the last two minutes), strongest first, to pick one to follow.
  struct Recent { uint8_t mac[6]; uint8_t ch; bool ble, randomAddr, named; int8_t rssi; char name[24]; uint32_t at; };  // named: it sent its own name
  size_t recent(Recent* out, size_t max);
  uint32_t openCount();        // open networks logged
  uint32_t rowsLogged();
  const char* logPath();       // "" if none
}
