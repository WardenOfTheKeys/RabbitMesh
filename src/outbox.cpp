// RabbitMesh outbox (see outbox.h, outbox_core.h).
#include "outbox.h"
#include <Preferences.h>
#include "outbox_core.h"
#include "node.h"
#include "history.h"
#include "app.h"

namespace outbox {

using namespace outboxcore;

static Outbox s_ob;
static bool s_loaded = false, s_on = true, s_dirty = false;
static uint32_t s_savedAt = 0;
// Noted by the node's callbacks (inside the mesh's receive), acted on in tick().
static volatile bool s_rpt = false;
static uint8_t s_pubs[4][6];
static volatile uint8_t s_pubN = 0;
// Channel posts just sent: did a repeater pass them on? (histId, ts, secret, when, repeats then)
struct Watch { uint32_t histId, ts, at; uint8_t secret[6]; };
static Watch s_watch[6];

static uint32_t mono() { return millis() / 1000; }
static uint32_t wall() { return app::timeValid() ? app::now() : 0; }

static void say(NodeEvent ev, uint32_t id) { if (g_node && g_node->onEvent) g_node->onEvent(ev, &id); }

static void load() {
  if (s_loaded) return;
  s_loaded = true;
  Preferences p;
  if (!p.begin("rm-outbox", true)) return;
  s_on = p.getBool("on", true);
  Entry e[MAX];
  const size_t n = p.getBytesLength("q") == sizeof e ? p.getBytes("q", e, sizeof e) : 0;
  p.end();
  if (!n || !s_on) return;
  // Back from a restart: what was waiting (or in flight) waits again, if its message is still here.
  for (int i = 0; i < MAX; i++) {
    if (!e[i].kind || !history.find(e[i].histId)) continue;
    s_ob.e[i] = e[i];
    s_ob.e[i].state = S_WAIT;
    s_ob.e[i].tryAt = 0;                 // may go as soon as the mesh is heard
    history.setStatus(e[i].histId, ST_WAITING);
  }
}
static void save() {
  Preferences p;
  if (!p.begin("rm-outbox", false)) return;
  p.putBool("on", s_on);
  // Only what the clock dated: without it, nothing says how old it is after a restart.
  Entry e[MAX];
  memcpy(e, s_ob.e, sizeof e);
  for (auto& x : e) if (!x.queuedWall) x = Entry();
  p.putBytes("q", e, sizeof e);
  p.end();
  s_dirty = false;
  s_savedAt = millis();
}

bool enabled() { load(); return s_on; }
void setEnabled(bool on) {
  load();
  s_on = on;
  if (!on) {                             // off: what was waiting has failed
    for (auto& x : s_ob.e) if (x.kind) { const uint32_t id = x.histId; x = Entry(); history.setStatus(id, ST_FAILED); }
  }
  save();
}

// Into the outbox (or back, after a round): says so, or says it failed.
static bool queue(Kind k, uint32_t histId, uint32_t ts, const uint8_t* key) {
  const int i = s_ob.find(histId);
  if (i >= 0 && s_ob.e[i].state == S_FLIGHT) {           // a round from the outbox didn't get through
    if (!s_ob.roundFailed(histId, wall(), mono())) return false;
    history.setStatus(histId, ST_WAITING);
    s_dirty = true;
    return true;
  }
  uint32_t dropped = 0;
  s_ob.add(k, histId, ts, key, wall(), mono(), &dropped);
  if (dropped) { history.setStatus(dropped, ST_FAILED); say(NodeEvent::Failed, dropped); }
  history.setStatus(histId, ST_WAITING);
  say(NodeEvent::Waiting, histId);
  s_dirty = true;
  return true;
}

bool dmGaveUp(const uint8_t* pub, uint32_t histId, uint32_t ts) {
  load();
  if (!s_on) return false;
  return queue(K_DM, histId, ts, pub);
}

void channelSent(uint32_t histId, const uint8_t* secret, uint32_t ts) {
  load();
  if (!s_on || s_ob.find(histId) >= 0) return;
  Watch* w = &s_watch[0];
  for (auto& x : s_watch) if (!x.histId || x.at < w->at) { w = &x; if (!x.histId) break; }
  w->histId = histId; w->ts = ts; w->at = mono();
  memcpy(w->secret, secret, 6);
}

void heardRepeater() { s_rpt = true; }
void heardContact(const uint8_t* pub) {
  const uint8_t n = s_pubN;
  if (n < 4) { memcpy(s_pubs[n], pub, 6); s_pubN = n + 1; }
}

// Send one that's due (in flight now).
static void send(Entry& x) {
  HistMsg* m = history.find(x.histId);
  if (!m || !g_node) { s_ob.done(x.histId); return; }
  char text[168];
  strlcpy(text, m->text, sizeof text);
  const uint8_t tries = m->attempts ? m->attempts : 1;
  if (x.kind == K_DM) {
    if (!g_node->contact(x.key)) { history.setStatus(x.histId, ST_FAILED); s_ob.done(x.histId); return; }
    history.setStatus(x.histId, ST_SENDING, tries < 250 ? tries + 1 : 250);
    if (!g_node->sendDM(x.key, text, x.histId, x.ts, 3)) {   // three tries a round, then it waits again
      // It couldn't even go out: this round is over.
      const uint32_t id = x.histId;
      if (!queue(K_DM, id, x.ts, x.key)) { history.setStatus(id, ST_FAILED); say(NodeEvent::Failed, id); }
      return;
    }
  } else {
    const int idx = g_node->findChannelBySecret(x.key);
    if (idx < 0) { history.setStatus(x.histId, ST_FAILED); s_ob.done(x.histId); return; }
    x.base = m->repeats;
    g_node->sendChannel((uint8_t)idx, text, x.histId, x.ts);
  }
  s_dirty = true;
}

void tick() {
  load();
  if (!s_on) { s_rpt = false; s_pubN = 0; return; }
  const uint32_t now = mono();

  // Channel posts just sent: none passed on in 30 s means no repeater heard it.
  for (auto& w : s_watch) {
    if (!w.histId || now - w.at < CH_LISTEN_S) continue;
    HistMsg* m = history.find(w.histId);
    if (m && !m->repeats && m->status == ST_SENT) queue(K_CH, w.histId, w.ts, w.secret);
    w = Watch();
  }

  // In flight: through (delivered, or passed on), or a channel round that heard nothing.
  for (int i = 0; i < MAX; i++) {
    Entry& x = s_ob.e[i];
    if (!x.kind || x.state != S_FLIGHT) continue;
    HistMsg* m = history.find(x.histId);
    if (!m) { s_ob.done(x.histId); s_dirty = true; continue; }
    if (m->status == ST_DELIVERED || (x.kind == K_CH && m->repeats > x.base)) {
      const uint32_t id = x.histId;
      s_ob.done(id); s_dirty = true;
      say(NodeEvent::OutboxSent, id);
      continue;
    }
    if (s_ob.listenOver(i, now)) {
      const uint32_t id = x.histId;
      if (queue(K_CH, id, x.ts, x.key)) continue;
      history.setStatus(id, ST_FAILED);
      say(NodeEvent::Failed, id);
    }
  }

  // Too old to send now.
  uint32_t gone[MAX];
  const int ng = s_ob.expire(wall(), gone, MAX);
  for (int k = 0; k < ng; k++) { history.setStatus(gone[k], ST_FAILED); say(NodeEvent::Failed, gone[k]); s_dirty = true; }

  // The mesh is back: send what's due.
  int due[MAX];
  if (s_rpt) {
    s_rpt = false;
    const int n = s_ob.heard(true, nullptr, now, due, MAX);
    for (int k = 0; k < n; k++) send(s_ob.e[due[k]]);
  }
  const uint8_t pn = s_pubN;
  for (uint8_t j = 0; j < pn; j++) {
    const int n = s_ob.heard(false, s_pubs[j], now, due, MAX);
    for (int k = 0; k < n; k++) send(s_ob.e[due[k]]);
  }
  s_pubN = 0;

  if (s_dirty && millis() - s_savedAt > 5000) save();
}

int count() { load(); return s_ob.count(); }
uint32_t idAt(int i) {
  for (const auto& x : s_ob.e) if (x.kind && i-- == 0) return x.histId;
  return 0;
}
bool waiting(uint32_t histId) { return s_ob.find(histId) >= 0; }
bool sendNow(uint32_t histId) {
  if (!s_ob.sendNow(histId, mono())) return false;
  send(s_ob.e[s_ob.find(histId)]);
  return true;
}
void cancel(uint32_t histId) {
  if (s_ob.find(histId) < 0) return;
  s_ob.done(histId);
  history.setStatus(histId, ST_FAILED);
  save();
}
String what(uint32_t histId) {
  const int i = s_ob.find(histId);
  if (i < 0) return String();
  const Entry& x = s_ob.e[i];
  if (x.state == S_FLIGHT) return String("sending again now");
  if (x.kind == K_CH) return String("waits for a repeater");
  const ContactInfo* c = g_node ? g_node->contact(x.key) : nullptr;
  return String("waits for ") + (c ? c->name : "them") + " or a repeater";
}

}  // namespace outbox
