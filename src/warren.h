// RabbitMesh: the Warren — the rabbit's level, badges and daily quests, earned for LISTENING with
// the Deck tools (networks heard, cameras and trackers spotted, miles wardriven, mesh friends).
// It watches the tools' own counters, so nothing else has to report to it; the logic is xp_core.h.
#pragma once
#include <Arduino.h>

namespace warren {
  void tick();            // from deck::tick: turns what the tools heard into XP
  void open();            // the Warren screen (Tools > warren)
  uint32_t level();       // for the lock screen's "Lv N"
  void levelProgress(uint32_t& into, uint32_t& cost);  // read-only, for the Tools banner
  uint8_t  mood();        // xpcore::Mood, for the rabbit's face and tips
  void countMessageSent();  // a mesh message you sent (chats.cpp), +XP
}
