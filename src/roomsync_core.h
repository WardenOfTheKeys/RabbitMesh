// RabbitMesh: getting a room server's posts flowing again after logging in.
//
// A room server remembers each client it has seen (its ACL), and how far it has pushed posts to
// it. Log in again with a blank (guest) password and it finds you there and keeps both: the old
// "sent up to" mark and, if pushes to you failed while you were away, the pause on pushing. So
// after forgetting a room and finding it again, the room looked empty or stuck. The fix: right
// after a login, one keep-alive carrying "send me what's newer than X", where X is the newest post
// this device actually holds from that room, or 1 (everything) when it holds none. A keep-alive
// also lifts the server's pause on pushing. 0 would mean "leave it" to the server, so never 0.
//
// Kept apart from the radio for the host tests (test/roomsync_core_test.cpp); node.cpp uses it.
#pragma once
#include <stdint.h>

namespace roomsynccore {

// A message in a room's chat that the room server pushed to us: someone else's post. Our own
// posts don't count: their time is our clock, and the server never pushes our own back to us.
inline bool pushedToUs(bool room, bool out, bool received) { return room && !out && received; }

// Walk the room's messages with see(), then since() is what to ask the server for.
struct Newest {
  uint32_t held = 0;
  void see(bool room, bool out, bool received, uint32_t ts) {
    if (pushedToUs(room, out, received) && ts > held) held = ts;
  }
  uint32_t since() const { return held ? held : 1; }
};

}  // namespace roomsynccore
