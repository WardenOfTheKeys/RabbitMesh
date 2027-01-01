// Meshtastic next to MeshCore, on one radio (Deck > Field, or Messages > New).
//
//   Both at once  the radio stays on MeshCore and looks over at Meshtastic's public channel many
//                 times a second, only long enough to notice a packet beginning there. MeshCore
//                 comes first: nothing of its own is interrupted, and it waits while a radio tool
//                 is open or running. The sums are in both_core.h. Off until switched on.
//   A visit       the radio goes over for some minutes and hears everything there; MeshCore
//                 hears nothing meanwhile. Starts with a press, and ends when its screen is left.
//
// A guest there either way: it never passes on what others send. Packets are in visit_core.h, the
// drawing in visit_draw.h.
#pragma once
#include <Arduino.h>

namespace visit {
  void open();
  void tick();                 // from deck::tick
  bool ownsRadio();            // the radio is on Meshtastic's channel: the mesh keeps off it
  void stepAside();            // the radio back on MeshCore now, if it's over there for a packet
  bool both();                 // both at once is switched on: the loop mustn't doze
  String line();               // for the Field menu
}
