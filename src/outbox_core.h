// RabbitMesh outbox: messages that couldn't get through wait here, and go out again when the mesh is
// back. A direct message that failed after all its tries waits for that contact or any repeater to
// be heard; a channel post that no repeater passed on waits for any repeater. Each goes out again
// with its original timestamp, so anyone who already has it doesn't see it twice.
//
// Kept apart from the radio and the screen so the host tests run it (test/outbox_core_test.cpp);
// outbox.cpp drives it. Times: mono is seconds since power-on (for the gap between rounds), wall
// is the clock's epoch, or 0 when the clock isn't set (for giving up on old messages).
#pragma once
#include <stdint.h>
#include <string.h>

namespace outboxcore {

constexpr uint8_t  MAX = 8;                   // waiting at once; the oldest gives up for a new one
constexpr uint32_t GAP_S = 60;                // at least this long between two rounds of one message
constexpr uint8_t  MAX_ROUNDS = 5;            // rounds after the first send, then it's failed
constexpr uint32_t EXPIRE_S = 12UL * 3600;    // older than this (by the clock) and it's failed
constexpr uint32_t CH_LISTEN_S = 30;          // a channel post: a repeater passes it on in this, or it waits

enum Kind : uint8_t { K_NONE = 0, K_DM = 1, K_CH = 2 };
enum State : uint8_t { S_WAIT = 1, S_FLIGHT = 2 };

struct Entry {
  uint8_t  kind;          // Kind; K_NONE: a free slot
  uint8_t  state;         // State
  uint8_t  rounds;        // rounds sent from the outbox so far
  uint8_t  base;          // a channel post: repeats heard before this round
  uint32_t histId;        // the message in History
  uint32_t ts;            // its original timestamp, sent again unchanged
  uint32_t queuedWall;    // when it first waited, by the clock (0: not set)
  uint32_t tryAt;         // mono: when it last went out (or started waiting)
  uint8_t  key[32];       // a DM: the contact's public key. A channel post: its secret's first 6 bytes
};

struct Outbox {
  Entry e[MAX] = {};

  int count() const { int n = 0; for (const auto& x : e) if (x.kind) n++; return n; }
  int find(uint32_t histId) const {
    for (int i = 0; i < MAX; i++) if (e[i].kind && e[i].histId == histId) return i;
    return -1;
  }

  // A message that didn't get through starts waiting. Already waiting (a round from the outbox
  // failed): see roundFailed. Full: the one waiting longest gives up for it, its histId in *dropped.
  // Returns its slot.
  int add(Kind k, uint32_t histId, uint32_t ts, const uint8_t* key, uint32_t wall, uint32_t mono, uint32_t* dropped) {
    if (dropped) *dropped = 0;
    int i = find(histId);
    if (i < 0) {
      for (int j = 0; j < MAX && i < 0; j++) if (!e[j].kind) i = j;
      if (i < 0) {
        i = 0;
        for (int j = 1; j < MAX; j++) if (e[j].tryAt < e[i].tryAt) i = j;
        if (dropped) *dropped = e[i].histId;
      }
      e[i] = Entry();
      e[i].kind = k;
      e[i].histId = histId;
      e[i].ts = ts;
      e[i].queuedWall = wall;
      memcpy(e[i].key, key, k == K_DM ? 32 : 6);
    }
    e[i].state = S_WAIT;
    e[i].tryAt = mono;
    return i;
  }

  // Something was heard: a repeater (any packet that came through one), or a contact (pub6: the
  // first 6 bytes of its key). The messages that may go out now are marked in flight and their slots
  // written to out. A DM goes for its contact or any repeater; a channel post only for a repeater.
  int heard(bool repeater, const uint8_t* pub6, uint32_t mono, int* out, int cap) {
    int n = 0;
    for (int i = 0; i < MAX && n < cap; i++) {
      Entry& x = e[i];
      if (!x.kind || x.state != S_WAIT || mono - x.tryAt < GAP_S) continue;
      const bool forMe = repeater || (x.kind == K_DM && pub6 && !memcmp(x.key, pub6, 6));
      if (!forMe) continue;
      x.state = S_FLIGHT;
      x.tryAt = mono;
      x.rounds++;
      out[n++] = i;
    }
    return n;
  }

  // Send it now (the owner asked): in flight whatever the gap. false if it isn't waiting.
  bool sendNow(uint32_t histId, uint32_t mono) {
    const int i = find(histId);
    if (i < 0 || e[i].state != S_WAIT) return false;
    e[i].state = S_FLIGHT;
    e[i].tryAt = mono;
    e[i].rounds++;
    return true;
  }

  // A round from the outbox didn't get through. true: it waits again. false: that was its last
  // round, or it's too old, and it's gone (failed).
  bool roundFailed(uint32_t histId, uint32_t wall, uint32_t mono) {
    const int i = find(histId);
    if (i < 0) return false;
    if (e[i].rounds >= MAX_ROUNDS || tooOld(e[i], wall)) { e[i] = Entry(); return false; }
    e[i].state = S_WAIT;
    e[i].tryAt = mono;
    return true;
  }

  // It got through (delivered, or a repeater passed it on), or the owner cancelled it.
  void done(uint32_t histId) { const int i = find(histId); if (i >= 0) e[i] = Entry(); }

  // A channel post in flight whose listening time is up.
  bool listenOver(int i, uint32_t mono) const {
    return e[i].kind == K_CH && e[i].state == S_FLIGHT && mono - e[i].tryAt >= CH_LISTEN_S;
  }

  // Waiting ones too old to send now: removed, their histIds written to out.
  int expire(uint32_t wall, uint32_t* out, int cap) {
    int n = 0;
    for (auto& x : e)
      if (x.kind && x.state == S_WAIT && tooOld(x, wall) && n < cap) { out[n++] = x.histId; x = Entry(); }
    return n;
  }

  static bool tooOld(const Entry& x, uint32_t wall) {
    return wall && x.queuedWall && wall > x.queuedWall && wall - x.queuedWall > EXPIRE_S;
  }
};

// The receiving side. A message from the outbox can arrive hours after it was written, and a copy
// of it may already be here (it got through before, only its receipt was lost). Its sender's
// timestamp is old, unlike anything just typed. So: a message whose own time is more than
// OLD_S behind our clock, with the same words from the same sender already received about that
// time (SKEW_S allows for the two clocks), is that copy. A fresh message is never matched
// this way, however often someone says "ok".
constexpr uint32_t OLD_S = 5 * 60, SKEW_S = 10 * 60;
inline bool lateResend(uint32_t senderTs, uint32_t now) { return now && senderTs && now > senderTs + OLD_S; }
// The copy held arrived about when the message was first sent (within SKEW_S either way): what a
// first try that got through looks like. A sender whose clock is off just isn't matched (it may
// show twice, never vanish): a new "ok" an hour behind can't be taken for one received since.
inline bool heldCopy(uint32_t senderTs, uint32_t heldAt) {
  return heldAt + SKEW_S >= senderTs && heldAt <= senderTs + SKEW_S;
}

}  // namespace outboxcore
