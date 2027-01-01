// RabbitMesh's visit to Meshtastic on the T-Deck and ThinkNode M9 (see visit.h).
#include "visit.h"
#include <Preferences.h>
#include <esp_heap_caps.h>
#include <target.h>
#include "app.h"
#include "backlight.h"
#include "board_pins.h"
#include "both_core.h"
#include "deck.h"
#include "fieldtools.h"
#include "haptic.h"
#include "logstore.h"
#include "node.h"
#include "settings.h"
#include "spectrum.h"
#include "ui.h"
#include "visit_aes.h"
#include "visit_core.h"
#include "visit_draw.h"
#include "wardrive.h"

#if RM_SYSTEM_UI
extern LogStore logs;
extern RADIO_CLASS radio;            // variants/*/target.cpp
#if INW_M9
extern CustomLR1110 radio_lr;        // variants/inw_m9/target.cpp: the M9's real radio
#endif

bool inwRadioFlagPending();          // MeshCore's RadioLibWrappers.cpp, by tools/patch_meshcore.py
void inwRadioSetIdle();

// ---- the radio: the only code that touches it ---------------------------------------------------
// MeshCore's own wrapper does the work, so both radios behave as they do for the mesh. Settings are
// changed in standby, and receive is armed again by the chip itself: the wrapper still believes it
// is receiving, and would leave it deaf.
namespace visitradio {
#if INW_M9
static CustomLR1110& chip() { return radio_lr; }
#else
static RADIO_CLASS& chip() { return radio; }
#endif
constexpr uint8_t SYNC_MESHTASTIC = 0x2B, SYNC_MESHCORE = 0x12;

static void drop() {                  // a packet that landed as we left belongs to the channel we left
  uint8_t b[256];
  chip().standby();
  radio_driver.recvRaw(b, sizeof b - 1);
  chip().standby();
}
static bool ready() { return radio_driver.isInRecvMode() && !radio_driver.isReceiving(); }
static bool tune(float mhz, float bw, uint8_t sf, uint8_t cr, int dbm) {
  drop();
  radio_driver.setParams(mhz, bw, sf, cr);
  radio_driver.setTxPower((int8_t)dbm);
  const bool ok = chip().setSyncWord(SYNC_MESHTASTIC) == RADIOLIB_ERR_NONE && chip().setPreambleLength(16) == RADIOLIB_ERR_NONE;
  radio_driver.setCADEnabled(true);   // listen before talking; the mesh sets its own again within 2 s of being back
  return chip().startReceive() == RADIOLIB_ERR_NONE && ok;
}
static bool home() {
  drop();
#if !INW_M9
  chip().standbyXOSC = false;
#endif
  const bool ok = chip().setSyncWord(SYNC_MESHCORE) == RADIOLIB_ERR_NONE;
  g_node->applyRadio(true);           // frequency, bandwidth, SF, CR, preamble, power, gain
  return chip().startReceive() == RADIOLIB_ERR_NONE && ok;
}
// Looking over and back (both meshes at once), as short as it can be: only what differs is set, and
// power and gain stay as they are. Receive is started by the wrapper, which so knows about it.
static bool listen() { uint8_t b[1]; inwRadioSetIdle(); radio_driver.recvRaw(b, 0); return radio_driver.isInRecvMode(); }
static bool quietHere() { return radio_driver.isInRecvMode() && !inwRadioFlagPending() && !chip().isReceiving(); }   // no packet arriving, or waiting to be read
static bool arriving() { return inwRadioFlagPending() || chip().isReceiving(); }
enum Look : int8_t { FAILED = -1, NOTHING = 0, TONE = 1 };
static Look look(float mhz, float bw, uint8_t sf, uint8_t cr, uint32_t patience) {
#if !INW_M9
  chip().standbyXOSC = true;          // its clock runs on between the steps: 5 ms saved on each
#endif
  chip().standby();
  radio_driver.setParams(mhz, bw, sf, cr);
  if (chip().setSyncWord(SYNC_MESHTASTIC) != RADIOLIB_ERR_NONE) return FAILED;
  ChannelScanConfig_t c = {};
#if INW_M9
  c.cad.symNum = 2;
#else
  c.cad.symNum = RADIOLIB_SX126X_CAD_ON_2_SYMB;
#endif
  c.cad.detPeak = c.cad.detMin = c.cad.exitMode = 0xFF;       // the library's own for this speed
  c.cad.irqFlags = RADIOLIB_IRQ_CAD_DEFAULT_FLAGS;
  c.cad.irqMask = RADIOLIB_IRQ_CAD_DEFAULT_MASK;
  if (chip().startChannelScan(c) != RADIOLIB_ERR_NONE) return FAILED;
  const uint32_t t0 = millis();
  while (digitalRead(PIN_LORA_DIO1) != HIGH) { if (millis() - t0 > patience) return FAILED; delay(1); }
  const int16_t r = chip().getChannelScanResult();
  if (r != RADIOLIB_LORA_DETECTED) return r == RADIOLIB_CHANNEL_FREE ? NOTHING : FAILED;
  return listen() ? TONE : FAILED;
}
static bool back() {
  const NodePrefs& p = g_node->prefs();
  chip().standby();
  const bool ok = chip().setSyncWord(SYNC_MESHCORE) == RADIOLIB_ERR_NONE;
  radio_driver.setParams(p.freq, p.bw, p.sf, p.cr);
  const bool on = listen();
#if !INW_M9
  chip().standbyXOSC = false;
#endif
  return ok && on;
}
static uint16_t preambleHere(uint8_t sf) { return RadioLibWrapper::preambleLengthForSF(sf); }
static void settle() { nav.waitPresented(); }      // the panel shares the radio's wires: not with a frame on its way
static int receive(uint8_t* b, int n) { return radio_driver.recvRaw(b, n); }
static bool send(const uint8_t* b, int n) { return radio_driver.startSendRaw(b, n); }
static bool sent() { return radio_driver.isSendComplete(); }
static void finish() { radio_driver.onSendFinished(); }
static uint32_t airtime(int n) { return radio_driver.getEstAirtimeFor(n); }
static float snr() { return radio_driver.getLastSNR(); }
static void aes(const uint8_t* in, uint8_t* out) {
  static const visitcore::Aes a(visitcore::PUBLIC_KEY);
  a(in, out);
}
#if INW_M9
constexpr uint32_t MODEL = 131;       // Meshtastic's number for a ThinkNode M9
#else
constexpr uint32_t MODEL = 50;        // and for a T-Deck
#endif
}  // namespace visitradio

namespace visit {
using namespace visitcore;

enum Where : uint8_t { HOME, GOING, AWAY, LEAVING };
enum State : uint8_t { HEARD, WAITS, ON_AIR, SENT, PASSED_ON, NOT_SENT };
constexpr int LOG_N = 40, RADIOS_N = 48, OUT_N = 6, TRIES = 3;
constexpr uint32_t CARD_MS = 3UL * 3600000UL;
struct Msg { uint32_t from, id, at; int8_t snr4; uint8_t hops; bool mine, direct, emoji; State state; char text[240]; };
struct Radio { uint32_t num, at; int8_t snr4; uint8_t hops; Card card; };
struct Out { uint8_t b[MOST]; uint8_t n, tries; bool text; uint32_t id, at; };
struct Store { Msg msg[LOG_N]; Radio radio[RADIOS_N]; Out out[OUT_N]; Seen seen; };
static Store* s = nullptr;
static int s_msgs = 0, s_radios = 0, s_outs = 0;   // messages oldest first
static Where s_where = HOME;
static uint32_t s_since = 0, s_until = 0, s_heard = 0, s_locked = 0, s_gen = 0, s_cardAt = 0, s_sendBy = 0;
static int s_sending = -1;
static bool s_retune = false;
static uint32_t s_busy = 0;          // since when the channel has been too busy to send
static String s_draft;               // written, but the visit was over
static uint32_t s_me = 0;
static uint8_t s_preset = 0, s_region = 255, s_mins = 10;      // region 255: from the mesh's frequency
static bool s_named = true, s_loaded = false;
// Both meshes at once (both_core.h): off until switched on, then it stays on, also after a restart.
static bool s_both = false, s_tell = true;
static bool s_side = false;          // on Meshtastic's channel for one packet, or to send
static uint32_t s_homeAt = 0, s_stay = 0, s_lookAt = 0, s_dtAt = 0, s_unread = 0;
static uint32_t s_looks = 0, s_tones = 0, s_caught = 0;
static uint8_t s_fails = 0;
static float s_hop = 12, s_apart = 0;          // measured: retuning there and back; from look to look
static bothcore::Allowance s_allow;
static bothcore::Share s_share;
static const char* s_paused = nullptr;
class VisitView;
static VisitView* s_view = nullptr;

bool ownsRadio() { return s_where == AWAY || s_where == LEAVING; }
static float meshMHz() { return g_node ? g_node->prefs().freq : 910.525f; }
static const Region& region() { return REGIONS[s_region < REGIONS_N ? s_region : regionFor(meshMHz())]; }
static const Preset& preset() { const Preset& p = PRESETS[s_preset < PRESETS_N ? s_preset : 0]; return slots(region(), p.bw) ? p : PRESETS[0]; }

static void load() {
  if (s_loaded) return;
  s_loaded = true;
  Preferences p;
  if (!p.begin("rm-visit", false)) return;
  s_me = p.isKey("num") ? p.getULong("num", 0) : 0;
  // Its own number there, made up: nothing in it says which MeshCore radio this is.
  while (s_me < 16 || s_me == EVERYONE) { s_me = esp_random(); p.putULong("num", s_me); }
  s_preset = p.getUChar("preset", 0);
  s_region = p.getUChar("region", 255);
  s_mins = constrain(p.getUChar("mins", 10), 2, 30);
  s_named = p.getBool("named", true);
  s_both = p.getBool("both", false);
  s_tell = p.getBool("tell", true);
  p.end();
}
static void keep() {
  Preferences p;
  if (!p.begin("rm-visit", false)) return;
  p.putUChar("preset", s_preset);
  p.putUChar("region", s_region);
  p.putUChar("mins", s_mins);
  p.putBool("named", s_named);
  p.putBool("both", s_both);
  p.putBool("tell", s_tell);
  p.end();
}
static String myName() {
  if (s_named && g_node && g_node->name()[0]) return String(g_node->name());
  char b[20];
  snprintf(b, sizeof b, "Rabbit %04lx", (unsigned long)(s_me & 0xFFFF));
  return String(b);
}

// ---- who and what was heard ------------------------------------------------------------------------
static Radio& radioOf(uint32_t num) {
  int k = 0;
  while (k < s_radios && s->radio[k].num != num) k++;
  if (k == s_radios) {
    if (s_radios < RADIOS_N) s_radios++;
    else { k = 0; for (int i = 1; i < RADIOS_N; i++) if ((int32_t)(s->radio[i].at - s->radio[k].at) < 0) k = i; }
    s->radio[k] = Radio();
    s->radio[k].num = num;
  }
  return s->radio[k];
}
static String nameOf(uint32_t num) {
  for (int k = 0; s && k < s_radios; k++) if (s->radio[k].num == num && (s->radio[k].card.name[0] || s->radio[k].card.tag[0]))
    return String(s->radio[k].card.name[0] ? s->radio[k].card.name : s->radio[k].card.tag);
  char b[20];
  snprintf(b, sizeof b, "Radio %04lx", (unsigned long)(num & 0xFFFF));       // as Meshtastic shows one it has no name for
  return String(b);
}
static Msg& add() {
  if (s_msgs == LOG_N) { memmove(s->msg, s->msg + 1, sizeof(Msg) * (LOG_N - 1)); s_msgs--; }
  s->msg[s_msgs] = Msg();
  s->msg[s_msgs].at = millis();
  s_gen++;
  return s->msg[s_msgs++];
}
static void mark(uint32_t id, State st) { for (int i = s_msgs - 1; i >= 0; i--) if (s->msg[i].mine && s->msg[i].id == id) { s->msg[i].state = st; s_gen++; return; } }
static void unqueue(int i) {
  for (int k = i; k + 1 < s_outs; k++) s->out[k] = s->out[k + 1];
  s_outs--;
  if (s_sending > i) s_sending--; else if (s_sending == i) s_sending = -1;
}
static Out* queue(uint32_t wait) {
  if (s_outs == OUT_N) return nullptr;
  Out& o = s->out[s_outs];
  o.tries = 0;
  o.text = false;
  o.at = millis() + wait + esp_random() % 400;
  return &o;
}
static Header header(uint32_t to, bool ack) {
  Header h = {};
  h.to = to; h.from = s_me; h.id = esp_random() | 1;
  h.limit = h.start = 3;
  h.wantAck = ack;
  h.channel = channelHash(preset().name);
  return h;
}
static bool queueCard(uint32_t to, bool wantReply) {
  Out* o = queue(200);
  if (!o) return false;
  const Header h = header(to, false);
  o->n = (uint8_t)makeCard(visitradio::aes, h, myName().c_str(), "\xF0\x9F\x90\xB0", visitradio::MODEL, wantReply, o->b);
  o->id = h.id;
  if (o->n) s_outs++;
  return o->n;
}
static void queueAck(uint32_t to, uint32_t id) {
  Out* o = queue(100);
  if (!o) return;
  const Header h = header(to, false);
  o->n = (uint8_t)makeAck(visitradio::aes, h, id, o->b);
  o->id = h.id;
  if (o->n) s_outs++;
}
static void say(const String& text) {
  if (!text.length()) return;
  s_draft = text;
  if (s_where != AWAY && !s_both) { nav.toast("you're home again. Visit, then Write: it's kept", 3000); return; }
  if (s_outs + 2 > OUT_N) { nav.toast("still sending. Press Write again: it's kept", 3000); return; }
  const bool first = !s_cardAt || millis() - s_cardAt > CARD_MS;
  if (first && queueCard(EVERYONE, false)) s_cardAt = max((uint32_t)millis(), (uint32_t)1);
  Out* o = queue(first ? 2500 : 0);
  if (!o) return;
  const Header h = header(EVERYONE, true);
  o->n = (uint8_t)makeText(visitradio::aes, h, text.c_str(), o->b);
  o->id = h.id;
  o->text = true;
  if (!o->n) return;
  s_draft = "";
  s_outs++;
  Msg& m = add();
  m.mine = true;
  m.id = h.id;
  m.state = WAITS;
  clean((const uint8_t*)text.c_str(), fit(text.c_str(), TEXT_MOST), m.text, sizeof m.text);
}
static bool watching();              // its screen is open and lit
static void openAgain();
static void arrived(const Msg& m) {
  if (watching()) { if (ui_settings.vibrate) haptic.buzz(1); return; }
  s_unread++;
  if (!s_tell) return;
  const String who = nameOf(m.from) + (m.emoji ? " reacts" : "");
  app::alertMeshtastic(who.c_str(), m.text, m.direct, [] { openAgain(); });
}
static void heard(uint8_t* b, int n) {
  Header h;
  if (!readHeader(b, n, h)) return;
  s_heard++;
  s_gen++;
  if (h.from == s_me) {                                     // somebody passed on what we sent
    for (int i = 0; i < s_outs; i++) if (s->out[i].id == h.id && s->out[i].tries && i != s_sending) { mark(h.id, PASSED_ON); unqueue(i); break; }
    return;
  }
  const bool mine = h.to == s_me, again = s->seen.again(h.from, h.id);
  const float snr = visitradio::snr();
  Radio& r = radioOf(h.from);
  if (!again) { r.at = millis(); r.snr4 = (int8_t)constrain((int)lroundf(snr * 4), -128, 127); r.hops = (uint8_t)hops(h); }
  Data d;
  bool ours = h.channel == channelHash(preset().name);
  if (ours) { crypt(visitradio::aes, h.from, h.id, b + HEADER, n - HEADER); ours = readData(b + HEADER, n - HEADER, d); }
  if (!ours) { if (!again) s_locked++; return; }
  if (again) { if (mine && h.wantAck && d.port == PORT_TEXT) queueAck(h.from, h.id); return; }     // it missed our first answer
  if (d.port == PORT_TEXT && (mine || h.to == EVERYONE)) {
    Msg& m = add();
    m.from = h.from; m.id = h.id; m.snr4 = r.snr4; m.hops = r.hops; m.direct = mine; m.emoji = d.emoji;
    clean(d.body, d.len, m.text, sizeof m.text);
    if (!m.text[0]) { s_msgs--; return; }
    if (mine && h.wantAck) queueAck(h.from, h.id);
    arrived(m);
  } else if (d.port == PORT_NAME) {
    Card c;
    if (readCard(d.body, d.len, c)) r.card = c;
    if (mine && d.wantReply && s_cardAt) queueCard(h.from, false);      // only once you've said hello yourself
  }
}

// ---- there and back -----------------------------------------------------------------------------------
static const char* why() {             // why it can't go just now
  if (!g_node || !app::radioOk()) return "The radio isn't working.";
  if (spectrum::ownsRadio()) return "Close the spectrum analyzer first.";
  if (wardrive::running()) return "Stop the wardrive first: it needs the radio.";
  if (field::rangeOn()) return "Stop the range test first: it needs the radio.";
  if (field::sosOn()) return "Your SOS is on. MeshCore keeps the radio until you stop it.";
  return nullptr;
}
static void go() {
  if (s_where != HOME) return;
  if (const char* w = why()) { nav.toast(w, 3000); return; }
  s_where = GOING;
  s_since = millis();
  s_gen++;
}
static void leave() {
  if (s_where == GOING) { s_where = HOME; s_gen++; }
  if (s_where == AWAY && !s_side) { s_where = LEAVING; s_gen++; }
}
static bool tuneThere() {
  const Preset& p = preset();
  return visitradio::tune(mhz(region(), p), p.bw, p.sf, p.cr, min((int)g_node->prefs().tx_power_dbm, (int)region().maxDbm));
}
// ---- both at once --------------------------------------------------------------------------------------
static bothcore::Air airHere() { const NodePrefs& p = g_node->prefs(); return {p.bw, (uint8_t)p.sf, visitradio::preambleHere((uint8_t)p.sf)}; }
static bothcore::Air airThere() { const Preset& p = preset(); return {p.bw, p.sf, 16}; }
static bool inUse() { return !dimmer.asleep() && dimmer.idleMs() < 1500; }         // somebody's rolling, typing or touching
static bothcore::Plan planNow() { return bothcore::plan(airHere(), airThere(), s_hop, inUse(), s_apart); }
// A radio tool is open or running: both-at-once waits, and the tool has the radio as it always had.
static const char* paused() {
  if (!g_node || !app::radioOk()) return "the radio isn't working";
  if (wardrive::running()) return "wardriving";
  if (field::rangeOn()) return "range test";
  if (field::sosOn()) return "SOS is on";
  if (deck::packetLogOn()) return "packet log";
  if (!nav.everyday()) return "a tool is open";
  return nullptr;
}
static void sideHome() {
  const bool ok = visitradio::home();
  const uint32_t now = millis();
  s_allow.away(now - s_since);
  s_share.add(true, now - s_since);
  s_where = HOME;
  s_side = false;
  s_homeAt = s_dtAt = max(now, (uint32_t)1);
  s_lookAt = 0;
  if (!ok) s_fails++;
}
static bool dueSoon(uint32_t now, int32_t within) { for (int i = 0; i < s_outs; i++) if ((int32_t)(s->out[i].at - now) <= within) return true; return false; }
static void setBoth(bool on);
static void bothTick(uint32_t now) {
  if (s_dtAt) { const uint32_t dt = min(now - s_dtAt, (uint32_t)2000); s_allow.home(dt); s_share.add(false, dt); }
  s_dtAt = max(now, (uint32_t)1);
  if (s_fails >= 5) { setBoth(false); logs.add(LOG_WARN, "both meshes off: the radio didn't answer"); nav.toast("Meshtastic is off: the radio didn't answer", 4000); return; }
  const char* p = paused();
  if (p != s_paused) { s_paused = p; s_gen++; }
  if (p) { s_lookAt = 0; return; }
  // MeshCore first: nothing of its own under way, and no answer expected.
  if (g_node->radioWorkPending() || g_node->expecting(now)) { s_homeAt = now; s_lookAt = 0; return; }
  if (dueSoon(now, 0)) {
    visitradio::settle();
    if (!visitradio::ready()) return;
    s_side = true;
    s_since = now;
    s_stay = now + 400;
    if (!tuneThere()) { sideHome(); return; }
    s_where = AWAY;
    return;
  }
  const bothcore::Plan pl = planNow();
  if (s_allow.spent || now - s_homeAt < (uint32_t)(pl.every - pl.away + .5f)) { if (s_allow.spent) s_lookAt = 0; return; }
  visitradio::settle();
  if (!visitradio::quietHere()) { s_homeAt = millis(); s_lookAt = 0; return; }        // a MeshCore packet is arriving
  const Preset& q = preset();
  const uint32_t t0 = micros(), at = millis();
  const visitradio::Look r = visitradio::look(mhz(region(), q), q.bw, q.sf, q.cr, (uint32_t)(bothcore::checkMs(airThere()) * 3) + 10);
  s_looks++;
  if (s_lookAt && at - s_lookAt < 1000) s_apart = s_apart ? s_apart * .95f + (at - s_lookAt) * .05f : (float)(at - s_lookAt);
  s_lookAt = max(at, (uint32_t)1);
  if (r == visitradio::TONE) {
    s_tones++;
    s_side = true;
    s_since = at;
    s_stay = millis() + bothcore::waitMs(airThere());
    s_where = AWAY;
    return;
  }
  const bool ok = visitradio::back();
  const float took = (micros() - t0) / 1000.0f;
  s_homeAt = millis();
  if (r == visitradio::NOTHING && ok) { s_fails = 0; s_hop = s_hop * .9f + constrain(took - bothcore::checkMs(airThere()), 1.0f, 200.0f) * .1f; return; }
  s_since = at;                       // it didn't go as it should: everything is set again, and after five in a row it's switched off
  s_fails++;
  sideHome();
}
static void setBoth(bool on) {
  s_both = on;
  s_fails = 0; s_looks = s_tones = s_caught = 0; s_apart = 0; s_lookAt = 0;
  s_homeAt = millis(); s_dtAt = 0; s_paused = nullptr;
  s_allow = bothcore::Allowance(); s_share = bothcore::Share();
  if (!on) {
    if (s_side && s_sending < 0) sideHome();
    for (int i = s_outs - 1; i >= 0; i--) if (i != s_sending) { if (s->out[i].text) mark(s->out[i].id, s->out[i].tries ? SENT : NOT_SENT); unqueue(i); }
  }
  keep();
  logs.add(LOG_INFO, on ? "both meshes: on" : "both meshes: off, MeshCore only");
  s_gen++;
}
static void askBoth() {
  confirm("Listen to both meshes?", "MeshCore comes first. The radio looks over at Meshtastic many times a second. While a Meshtastic message comes in, MeshCore can miss one. Uses more battery. Pauses while a tool is open.", [] { setBoth(true); });
}
void stepAside() {                    // the spectrum analyzer wants the radio this instant
  if (!s_side) return;
  const uint32_t t0 = millis();
  while (s_sending >= 0 && millis() - t0 < 3000 && !visitradio::sent()) delay(2);
  if (s_sending >= 0) { visitradio::finish(); Out& o = s->out[s_sending]; const int i = s_sending; s_sending = -1; if (o.text && o.tries < TRIES) o.at = millis() + 8000; else unqueue(i); }
  sideHome();
}
bool both() { return s_both; }

static void comeHome(const char* toast) {
  const bool ok = visitradio::home();
  s_where = HOME;
  for (int i = 0; i < s_outs; i++) if (s->out[i].text) mark(s->out[i].id, s->out[i].tries ? SENT : NOT_SENT);
  s_outs = 0;
  s_sending = -1;
  s_gen++;
  logs.add(ok ? LOG_INFO : LOG_WARN, ok ? "visit over: MeshCore has the radio" : "visit over: the radio didn't answer");
  if (toast) nav.toast(toast, 3000);
}

static bool start() {
  load();
  if (!s) s = (Store*)heap_caps_calloc(1, sizeof(Store), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  return s;
}
void tick() {
  const uint32_t now = millis();
  if (!s_loaded && now > 15000 && g_node) { if (!start()) s_both = false; }        // left on before the restart
  if (s_where == HOME) { if (s_both && s) bothTick(now); return; }
  if (s_where == GOING) {
    if (why()) { leave(); return; }
    // First MeshCore finishes what it's doing; a busy mesh is given 8 s.
    const uint32_t waited = now - s_since;
    if (waited > 20000) { leave(); nav.toast("MeshCore is busy. Try again in a moment", 3000); return; }
    if (!visitradio::ready() || (g_node->radioWorkPending() && waited < 8000)) return;
    if (!tuneThere()) { comeHome("the radio wouldn't switch"); return; }
    s_where = AWAY;
    s_heard = s_locked = 0;
    s_until = now + s_mins * 60000UL;
    s_gen++;
    logs.add(LOG_INFO, "visit: radio on Meshtastic, MeshCore paused");
    return;
  }
  if (s_sending >= 0) {                                       // nothing else until it's out
    const bool done = visitradio::sent();
    if (!done && (int32_t)(now - s_sendBy) < 0) return;
    visitradio::finish();
    Out& o = s->out[s_sending];
    const int i = s_sending;
    s_sending = -1;
    if (!o.text) { unqueue(i); return; }
    mark(o.id, SENT);
    if (o.tries >= TRIES) unqueue(i);
    else o.at = now + visitradio::airtime(o.n) * 3 + 6000 + esp_random() % 2000;      // heard from nobody by then: once more
    return;
  }
  uint8_t b[256];
  const int n = visitradio::receive(b, MOST);
  if (n > 0) heard(b, n);
  if (s_side) {                                                // one packet, then home
    if (n > 0) { s_caught++; s_fails = 0; s_stay = now + 30; }
    else if (visitradio::arriving()) { if ((int32_t)(s_stay - now) < 60) s_stay = now + 60; }
    if (paused() || !s_both || s_retune || now - s_since > 20000 || ((int32_t)(now - s_stay) >= 0 && !dueSoon(now, 1500))) { s_retune = false; sideHome(); return; }
  }
  if (s_where == AWAY && !s_side && (int32_t)(now - s_until) >= 0) s_where = LEAVING;
  if (s_where == LEAVING) { comeHome("home again: MeshCore is listening"); return; }
  if (s_retune) { s_retune = false; if (!tuneThere()) { comeHome("the radio wouldn't switch"); return; } }
  for (int i = 0; i < s_outs; i++) {
    Out& o = s->out[i];
    if ((int32_t)(now - o.at) < 0) continue;
    if (!visitradio::ready()) {                                // somebody's talking: wait, but not for ever
      if (!s_busy) s_busy = max(now, (uint32_t)1);
      if (now - s_busy < 10000) { o.at = now + 200 + esp_random() % 800; return; }
    }
    s_busy = 0;
    o.tries++;
    if (!visitradio::send(o.b, o.n)) { if (o.text) mark(o.id, NOT_SENT); unqueue(i); return; }
    s_sending = i;
    s_sendBy = now + visitradio::airtime(o.n) * 2 + 1500;
    if (o.text) mark(o.id, ON_AIR);
    return;
  }
}

// ---- its menus -----------------------------------------------------------------------------------------
static void whoMenu() {
  auto* m = new MenuView("Who's there");
  m->rebuild = [](MenuView& v) {
    if (!s || !s_radios) { v.info("nobody heard yet", []() -> String { return String(""); }); return; }
    int order[RADIOS_N];
    for (int i = 0; i < s_radios; i++) { int k = i; while (k && (int32_t)(s->radio[i].at - s->radio[order[k - 1]].at) > 0) { order[k] = order[k - 1]; k--; } order[k] = i; }
    for (int i = 0; i < s_radios; i++) {
      const Radio r = s->radio[order[i]];
      char nm[40];
      sanitize(nameOf(r.num).c_str(), nm, sizeof nm);
      v.value(nm, [r]() -> String {
        char b[32];
        if (r.hops) snprintf(b, sizeof b, "%d hop%s", r.hops, r.hops == 1 ? "" : "s"); else snprintf(b, sizeof b, "direct, %d dB", (int)lroundf(r.snr4 / 4.0f));
        return String(b);
      }, [r] {
        if (r.card.name[0]) { nav.toast("write on the channel: everyone there sees it", 3000); return; }
        if (s_where != AWAY && !s_both) { nav.toast("you're home: visit to ask their name"); return; }
        confirm("Ask their name?", "It also tells them yours: " + myName(), [r] { if (queueCard(r.num, true)) { s_cardAt = max((uint32_t)millis(), (uint32_t)1); nav.toast("asked"); } else nav.toast("still sending the last ones"); });
      });
    }
  };
  m->rebuild(*m);
  nav.push(m);
}
static void changed() { keep(); if (ownsRadio()) s_retune = true; s_gen++; }
static void optionsMenu() {
  auto* m = new MenuView("Meshtastic");
  m->submenu("who's there", [] { whoMenu(); }, []() -> String { return String(s_radios); });
  m->toggle("both meshes at once", [] { return s_both; }, [] { if (s_both) setBoth(false); else if (s_where != HOME) nav.toast("hop home first"); else askBoth(); });
  m->toggle("tell me of messages", [] { return s_tell; }, [] { s_tell = !s_tell; keep(); });
  m->adjust("a visit lasts", []() -> String { return String(s_mins) + " min"; }, [](int d) { static const uint8_t M[] = {2, 5, 10, 20, 30}; int i = 0; for (int k = 0; k < 5; k++) if (M[k] <= s_mins) i = k; s_mins = M[constrain(i + d, 0, 4)]; keep(); });
  m->adjust("channel", []() -> String { return String(preset().name); }, [](int d) {
    int i = s_preset;
    do i = (i + (d > 0 ? 1 : PRESETS_N - 1)) % PRESETS_N; while (!slots(region(), PRESETS[i].bw));
    s_preset = (uint8_t)i;
    changed();
  });
  m->adjust("region", []() -> String { return String(region().name) + (s_region < REGIONS_N ? "" : " (auto)"); }, [](int d) {
    const int i = ((s_region < REGIONS_N ? s_region + 1 : 0) + (d > 0 ? 1 : REGIONS_N)) % (REGIONS_N + 1);
    s_region = i ? (uint8_t)(i - 1) : 255;
    changed();
  });
  m->info("frequency", []() -> String { char b[20]; snprintf(b, sizeof b, "%.3f MHz", mhz(region(), preset())); return String(b); });
  m->toggle("use my name there", [] { return s_named; }, [] { s_named = !s_named; s_cardAt = 0; keep(); });
  m->info("they see", []() -> String { char b[40]; sanitize(myName().c_str(), b, sizeof b); return String(b); });
  m->header("BOTH AT ONCE");
  m->info("now", []() -> String { return String(!s_both ? "off" : s_paused ? s_paused : s_allow.spent ? "MeshCore's turn" : "listening to both"); });
  m->info("hears of MeshCore", []() -> String { if (!g_node) return String("-"); return s_both && !s_paused ? "about " + String((int)(planNow().here * (100 - s_share.awayPct()) / 100)) + "%" : String("everything"); });
  m->info("hears of Meshtastic", []() -> String { return s_both && !s_paused && g_node ? "about " + String((int)planNow().there) + "%" : String("nothing now"); });
  m->info("looks over", []() -> String { char b[40]; if (!s_looks) return String("not yet"); snprintf(b, sizeof b, "every %d ms, %d away", (int)lroundf(s_apart ? s_apart : planNow().every), (int)lroundf(planNow().away)); return String(b); });
  m->info("packets caught", []() -> String { char b[40]; snprintf(b, sizeof b, "%lu of %lu tones", (unsigned long)s_caught, (unsigned long)s_tones); return String(b); });
  m->header("GOOD TO KNOW");
  m->info("The channel", []() -> String { return String("is public: anyone can read it"); });
  m->info("Your first message", []() -> String { return String("also sends that name"); });
  m->info("Private messages", []() -> String { return String("can't be sent from here yet"); });
  nav.push(m);
}

// ---- the screen ------------------------------------------------------------------------------------------
class VisitView : public View {
public:
  bool everyday() override { return true; }
  VisitView() { s_view = this; }
  ~VisitView() override { if (s_view == this) s_view = nullptr; leave(); }
  void draw(Canvas& g) override {
    visitui::Said said[LOG_N];
    char detail[8][32];
    String who[8];
    visitui::Model m = model();
    m.said = said;
    for (int k = 0; k < 8 && _back + k < s_msgs; k++) {
      const Msg& q = s->msg[s_msgs - 1 - _back - k];
      who[k] = q.mine ? String("You") : nameOf(q.from) + (q.direct ? ", just to you" : q.emoji ? " reacts" : "");
      if (q.mine) { static const char* const W[] = {"", "Waiting", "On the air...", "Sent", "Passed on", "Not sent"}; strlcpy(detail[k], W[q.state], sizeof detail[k]); }
      else {
        const uint32_t mn = (millis() - q.at) / 60000;
        char a[16];
        if (!mn) strcpy(a, "now"); else if (mn < 60) snprintf(a, sizeof a, "%u min", (unsigned)mn); else snprintf(a, sizeof a, "%u h", (unsigned)min(mn / 60, (uint32_t)999));
        if (q.hops) snprintf(detail[k], sizeof detail[k], "%d hop%s   %s", q.hops, q.hops == 1 ? "" : "s", a); else snprintf(detail[k], sizeof detail[k], "%d dB   %s", (int)lroundf(q.snr4 / 4.0f), a);
      }
      said[k] = {who[k].c_str(), detail[k], q.text, q.mine, q.direct};
      m.n = k + 1;
    }
    visitui::screen(g, nav.theme(), m, millis());
    const bool f = _keys && _focus == 2;
    if (f) burrow::ui::foot(g, nav.theme(), "Center: options", "Options");
    else burrow::ui::foot(g, nav.theme(), !s_msgs ? "It never relays for others" : rmtools::keypad ? "Up and down scroll" : "Drag to scroll", "Options");
    if (f) g.drawRoundRect(2, 219, 316, 20, 4, rmtools::Ink(nav.theme()).accent);
  }
  void tick() override {
    if (s_unread && watching()) { s_unread = 0; dirty = true; }
    if (s_gen != _gen) { if (_back && s_msgs > _msgs) _back += s_msgs - _msgs; _gen = s_gen; _msgs = s_msgs; dirty = true; }
    _back = constrain(_back, 0, max(0, s_msgs - 1));
    if (!dimmer.asleep() && millis() - _at > (s_msgs ? 1000 : 260)) { _at = millis(); dirty = true; }
  }
  void rotate(int d) override { move(d); }
  bool roll(int dx, int dy) override { if (dx) move(dx); if (dy) scroll(-dy); return true; }
  void press() override {
    if (!_keys) { _keys = true; dirty = true; return; }
    act(_focus);
  }
  void key(char c) override { if (c == 'w' && canWrite()) write(); if (c == 'o') optionsMenu(); }
  bool touch(const TouchEvent& e) override {
    if (e.type == TouchEvent::Down) { _drag = 0; return true; }
    if (e.type == TouchEvent::Drag) { _drag += e.dy; while (abs(_drag) >= 30) { const int k = _drag > 0 ? 1 : -1; scroll(k); _drag -= k * 30; } return true; }
    if (e.type != TouchEvent::Tap) return false;
    visitui::Model m = model();
    const int i = visitui::hit(m, e.x, e.y);
    if (i < 0) return false;
    act(i);
    return true;
  }
private:
  int _focus = 1, _back = 0, _drag = 0, _msgs = s_msgs;
  bool _keys = burrow::ui::keypad;
  uint32_t _at = 0, _gen = 0;
  visitui::Model model() {
    visitui::Model m = {};
    m.both = s_both;
    m.away = !s_both && (s_where == AWAY || s_where == LEAVING);
    m.moving = s_where == GOING;
    snprintf(m.where, sizeof m.where, "%s  %.3f", preset().name, mhz(region(), preset()));
    if (m.away) { const uint32_t left = (int32_t)(s_until - millis()) > 0 ? (s_until - millis()) / 1000 : 0; snprintf(m.right, sizeof m.right, "Home in %u:%02u", (unsigned)(left / 60), (unsigned)(left % 60)); }
    else strcpy(m.right, m.both ? s_paused ? "Paused" : "On both" : m.moving ? "Hopping over..." : "On MeshCore");
    if (m.away || m.both) snprintf(m.count, sizeof m.count, "%u heard, %d radio%s", (unsigned)min(s_heard, (uint32_t)99999), s_radios, s_radios == 1 ? "" : "s");
    m.n = s_msgs ? 1 : 0;
    m.newer = _back;
    m.left = m.away || m.both ? "Write" : m.moving ? nullptr : "Use both";
    static char go[28];
    snprintf(go, sizeof go, "Visit %d min", s_mins);
    m.go = m.both ? "Stop" : m.away ? "Hop home" : m.moving ? "Stay here" : go;
    m.note = m.both ? s_paused : s_where == HOME ? why() : nullptr;
    if (!m.left && _focus == 0) _focus = 1;
    m.focus = _keys ? _focus : m.left ? 0 : 1;
    return m;
  }
  void move(int d) { _keys = true; _focus = constrain(_focus + (d > 0 ? 1 : -1), s_where == GOING ? 1 : 0, 2); dirty = true; }
  bool canWrite() { return s_both || s_where == AWAY; }
  void scroll(int d) { _back = constrain(_back + d, 0, max(0, s_msgs - 1)); dirty = true; }
  void write() {
    _back = 0;
    if (!s_both && (int32_t)(s_until - millis()) < 180000) s_until = millis() + 180000;       // time to write it
    prompt("To everyone there", "public Meshtastic channel", s_draft, TEXT_MOST, [](const String& t) { say(t); }, false, true);
  }
  void act(int i) {
    if (i == 2) optionsMenu();
    else if (i == 0) { if (canWrite()) write(); else if (s_where == HOME) askBoth(); }
    else if (s_both) setBoth(false);
    else if (i == 1) { if (s_where == HOME) go(); else leave(); }
    dirty = true;
  }
};

static bool watching() { return s_view && nav.top() == s_view && !dimmer.asleep(); }
static void openAgain() { if (s_view) nav.popTo(s_view); else open(); }
void open() {
  if (!start()) { nav.toast("not enough memory just now"); return; }
  nav.push(new VisitView());
}
String line() {
  if (s_unread) return String((int)s_unread) + " new";
  return String(s_both ? "on, with MeshCore" : ownsRadio() ? "visiting" : "say hello");
}

}  // namespace visit
#endif
