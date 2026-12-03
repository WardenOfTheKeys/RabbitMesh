// Team: this T-Deck as a member of a MeshCore Open TAK team, the same team the ATAK
// plugin and Wadamesh-tak standalones join. Teammates' positions, shared pins and
// SOS alerts travel as small binary messages on one private channel (Mesh-ATAK,
// github.com/WardenOfTheKeys/Mesh-ATAK, with Wadamesh-tak's core, GPL-3.0); this is the T-Deck's side of it: the radio, the
// GPS, the files, the screens, and teammates and pins on the map.
#pragma once
#include <Arduino.h>

namespace team { class Core; }
namespace teammap { class TeamMap; }

namespace teamui {
  void begin();                // after the node is up
  void tick();                 // from field::tick(): beacons and alert repeats, screen off too
  bool wantsGps();             // on, and sharing our position
  bool on();                   // switched on, with its channel joined
  team::Core* core();          // null before begin()
  teammap::TeamMap* map();     // the same, with the team's drawings (Mesh-ATAK)
  uint32_t version();          // goes up whenever teammates, pins or alerts change

  // From the node (node.cpp). Channel data with the team's data type, and channel text:
  // onText is true for MeshCore TEAM's tracking lines, which aren't chat.
  void onData(int channelIdx, const uint8_t* data, size_t len);
  bool onText(int channelIdx, const char* sender, const char* body, uint32_t sentEpoch);
  // A direct message: one holding a team join link (MeshCore Open TAK's) offers to join.
  void onDM(const char* from, const char* text);

  void open();                 // the Team screen (the Deck's tile)
  String tileText();           // a few words for the Deck tile
}
