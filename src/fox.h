// RabbitMesh fox hunt: find a transmitter by walking toward it.
//
//   Any signal  passive: the strength of every packet the radio hears. The mesh carries on
//               as normal. Good for finding whatever is busy on the channel.
//   Repeater    pick one repeater (or room or sensor) and the T-Deck pings it zero-hop every
//               8 s; its answer's strength drives the meter. Finds a particular node.
//   Bluetooth   the same for a Bluetooth device, by its address (passive: it only listens).
//               Devices on a fixed address are listed first; a phone's random address changes
//               every few minutes, and then it can't be followed by it.
//   WiFi        press to list the WiFi networks in range (strongest first), pick one with < >;
//               the T-Deck then scans just that access point (by its address, on its channel)
//               about once a second and its strength drives the meter, on a WiFi scale
//               (-95 to -30 dBm). Finds a router, a hotspot, a camera's WiFi.
//
//   From Watch  "walk it down" on any camera, sensor, tag or drone. What isn't a WiFi network (a
//               camera's probes, a body camera, a drone) is listened for: every frame it sends is a
//               reading, on its channel, or round them all when it goes quiet. A tag that changes
//               its address is picked up again only when one new tag of its kind is all there is,
//               and the screen says so. A drone also shows where it says it is.
//
// Any signal and Repeater hear LoRa only (the mesh radio); WiFi uses the ESP32's own radio,
// borrowing it like the WiFi + BT wardrive does. A running wardrive pauses while you follow
// something and carries on after; the flock hunt's listening has to be stopped first.
//
// A big meter of the smoothed signal with the peak marked, "stronger / weaker / steady", and a
// Geiger-counter click that speeds up and rises in pitch as you close in (`s` turns it off).
// The logic is in fox_core.h.
#pragma once

#include <stdint.h>

namespace fox {
  void open();
  // Straight to one WiFi network (ble false: its BSSID and channel) or Bluetooth device (its
  // address), from the WiFi + BT wardrive's "follow one".
  void follow(bool ble, const uint8_t mac[6], uint8_t ch, bool randomAddr, const char* name);
  // Straight to something Watch or the Flock hunt found: a camera, a sensor, a tag, a drone.
  struct Quarry {
    bool ble = false;
    uint8_t mac[6] = {};
    uint8_t ch = 0;                 // the WiFi channel it was heard on, 0 not known
    bool network = false;           // a WiFi network: a scan finds it. If not, it's listened for
    bool changes = false;           // its Bluetooth address is one it changes (tags do)
    uint8_t kind = 0;               // watchcore::Kind, to know it again when it has changed
    const char* label = nullptr;    // whose, for the same
    char name[24] = "";
    char serial[21] = "";           // a drone's, which stays the same whatever address it sends from
  };
  void follow(const Quarry& q);
}
