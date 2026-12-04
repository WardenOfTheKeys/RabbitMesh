// RabbitMesh outbox: messages that couldn't get through wait, and go out again when the mesh is
// back (outbox_core.h has the rules). A direct message that failed after all its tries waits for
// that contact or any repeater to be heard; a channel post no repeater passed on within 30 s waits
// for a repeater. Settings > Messages > "resend when back in range" turns it off.
#pragma once
#include <Arduino.h>

namespace outbox {
  // From the node (node.cpp). Cheap: they only note what happened; tick() acts on it.
  bool dmGaveUp(const uint8_t* pub, uint32_t histId, uint32_t ts);   // true: it waits (not failed)
  void channelSent(uint32_t histId, const uint8_t* secret, uint32_t ts);
  void heardRepeater();
  void heardContact(const uint8_t* pub);

  void tick();                      // from the loop: sends what's due, gives up on what's too old

  bool enabled();
  void setEnabled(bool on);
  int  count();                     // waiting now
  uint32_t idAt(int i);             // the i-th waiting message's history id (0: none)
  bool waiting(uint32_t histId);
  bool sendNow(uint32_t histId);    // send it now, whatever the gap
  void cancel(uint32_t histId);     // stop: it's marked failed
  String what(uint32_t histId);     // "waits for Alice or a repeater" / "waits for a repeater"
}
