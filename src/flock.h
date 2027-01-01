// RabbitMesh Flock hunt: find Flock Safety ALPR cameras two ways and check one against the other.
//
//   The map     where the community has mapped ALPRs (OpenStreetMap, via the deflock-data
//               project's daily file), on the SD card. "Update camera map" downloads it over
//               Squatch's WiFi at most once a day and keeps the cameras within a radius of you;
//               tools/alpr_extract.py builds the same file on a computer for a whole state or
//               country. With a map, the T-Deck warns as you come within 300 m of a camera.
//   The radio   listening (promiscuous, receive-only) for what a camera sends: its WiFi probe
//               requests and, as a weak extra, its battery pack's Bluetooth. Signatures and
//               confidence tiers from the flock-you project; how much each is worth, and the
//               words for it, in flock_core.h (most of the prefixes are ordinary laptop radios).
//   Both        the camera's own signature heard within 150 m of a mapped one "fits"; heard with
//               nothing mapped near it is "not on the map": worth a look, then OpenStreetMap.
//               Being near a mapped camera never makes a weak match any surer.
//
// While listening, the WiFi radio hops channels 11/6/1 and the WiFi + BT wardrive must be stopped;
// with the T-Deck's WiFi on it listens on Bluetooth only. The strongest camera heard drives a Geiger
// click (fox_core.h) to walk up to it. Detections go to /rabbit/flock/flock-<date>-<time>.csv.
//
// Nothing here transmits at a camera; the only thing ever sent is the one map download.
#pragma once
#include <Arduino.h>

namespace flockhunt {
  void tick();                 // from deck::tick
  bool wantsGps();             // listening, or approach alerts usable now (screen on, or a trip/drive/wardrive)
  bool listening();
  // Listening on or off from elsewhere (Watch's skimmer check): true if it's listening now; if it
  // can't (the T-Deck's WiFi is on, the wardrive is running), a toast says why.
  // keep: a pause (the fox hunt has the radio): what was heard stays in the list.
  bool listen(bool on, bool keep = false);
  // Bluetooth checks often and long (a skimmer check), or at the usual 20%.
  void fastBluetooth(bool on);
  bool bluetoothListening();   // and its Bluetooth checks are really coming back
  uint32_t mappedCount();      // cameras in the file on the card
  void updateMap();            // download the camera map now (says why not, if it can't)
  // For the map: the mapped cameras loaded round where you are (dir in degrees, -1 unknown).
  void eachMapped(void (*fn)(void* ctx, float lat, float lon, int dir, int idx), void* ctx);
  String mappedSummary(int idx);   // "Flock Safety camera, faces NE", for the map's card
  String mappedOperator(int idx);  // who runs it, or ""
  void openMenu();
  // For Drive mode (drive.cpp): the approach warnings on for the drive, the setting left alone, and
  // how many different mapped cameras it came within 300 m of.
  void driveAlerts(bool on);
  uint32_t camerasPassed();
}
