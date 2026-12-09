// RabbitMesh Motion (see motion.h; the detector is motion_core.h).
#include "motion.h"
#include "motion_core.h"
#include "tool_draw.h"
#include "ui.h"
#include "app.h"
#include "audio_jingle.h"
#include "netwifi.h"
#include "wifidrive.h"
#include "flock.h"
#include "logstore.h"
#include <WiFi.h>
#include <esp_wifi.h>
#include "ping/ping_sock.h"
#include "lwip/ip_addr.h"

extern LogStore logs;

namespace motion {

using motioncore::Detector;

// ---- frames from the WiFi driver --------------------------------------------------------------
// The driver calls back on its own task: copy the frame into a small ring and leave. The page
// empties it from the loop.
struct Frame { int8_t iq[motioncore::CSI_BYTES]; uint32_t ms; int8_t rssi; };
static constexpr int RING = 16;
static Frame* s_ring = nullptr;
static volatile uint16_t s_head = 0, s_tail = 0;
static volatile uint32_t s_dropped = 0;
static portMUX_TYPE s_mux = portMUX_INITIALIZER_UNLOCKED;
static uint8_t s_bssid[6];

static void onCsi(void*, wifi_csi_info_t* info) {
  if (!info || !info->buf || info->len < motioncore::CSI_BYTES || !s_ring) return;
  if (memcmp(info->mac, s_bssid, 6)) return;            // only the router's own frames: one link
  portENTER_CRITICAL(&s_mux);
  const uint16_t next = (s_head + 1) % RING;
  if (next == s_tail) { s_dropped++; portEXIT_CRITICAL(&s_mux); return; }
  Frame& f = s_ring[s_head];
  memcpy(f.iq, info->buf, motioncore::CSI_BYTES);
  f.ms = millis();
  f.rssi = info->rx_ctrl.rssi;
  s_head = next;
  portEXIT_CRITICAL(&s_mux);
}
static bool take(Frame& out) {
  portENTER_CRITICAL(&s_mux);
  if (s_tail == s_head) { portEXIT_CRITICAL(&s_mux); return false; }
  out = s_ring[s_tail];
  s_tail = (s_tail + 1) % RING;
  portEXIT_CRITICAL(&s_mux);
  return true;
}

// ---- starting and stopping --------------------------------------------------------------------
static esp_ping_handle_t s_ping = nullptr;
static wifi_ps_type_t s_psWas = WIFI_PS_MIN_MODEM;
static bool s_running = false;

// Why it can't run now, or "" when it can.
static String blocker() {
  if (flockhunt::listening()) return "stop Watch listening first";
  if (wifidrive::running()) return "stop the WiFi/BT wardrive first";
  if (!wifi::enabled()) return "needs wifi: Settings > WiFi";
  if (!wifi::connected()) return String("waiting for wifi: ") + wifi::shortStatus();
  return "";
}

static bool start() {
  if (s_running) return true;
  if (blocker().length()) return false;
  if (!s_ring) s_ring = (Frame*)malloc(sizeof(Frame) * RING);
  if (!s_ring) return false;
  s_head = s_tail = 0;
  memcpy(s_bssid, WiFi.BSSID(), 6);
  esp_wifi_get_ps(&s_psWas);
  esp_wifi_set_ps(WIFI_PS_NONE);                          // power saving skips frames between beacons
  wifi_csi_config_t cfg = {};
  cfg.lltf_en = true;                                     // the legacy field: every frame has it
  cfg.htltf_en = false;
  cfg.stbc_htltf2_en = false;
  cfg.ltf_merge_en = false;
  cfg.channel_filter_en = false;                          // keep the carriers independent
  cfg.manu_scale = false;
  if (esp_wifi_set_csi_config(&cfg) != ESP_OK || esp_wifi_set_csi_rx_cb(&onCsi, nullptr) != ESP_OK ||
      esp_wifi_set_csi(true) != ESP_OK) {
    esp_wifi_set_ps(s_psWas);
    logs.add(LOG_WARN, "motion: the wifi driver refused channel data");
    return false;
  }
  // Something to listen to: the router answers a ping 20 times a second (tiny, on the LAN only).
  esp_ping_config_t pc = ESP_PING_DEFAULT_CONFIG();
  const IPAddress gw = WiFi.gatewayIP();
  IP_ADDR4(&pc.target_addr, gw[0], gw[1], gw[2], gw[3]);
  pc.count = ESP_PING_COUNT_INFINITE;
  pc.interval_ms = 50;
  pc.timeout_ms = 1000;
  pc.data_size = 8;
  esp_ping_callbacks_t cbs = {};
  if (esp_ping_new_session(&pc, &cbs, &s_ping) == ESP_OK) esp_ping_start(s_ping);
  else s_ping = nullptr;                                  // still runs on the router's beacons, slowly
  s_running = true;
  logs.add(LOG_INFO, "motion: listening through the router (%s)", wifi::ssid());
  return true;
}

static void stop() {
  if (!s_running) return;
  if (s_ping) { esp_ping_stop(s_ping); esp_ping_delete_session(s_ping); s_ping = nullptr; }
  esp_wifi_set_csi(false);
  esp_wifi_set_csi_rx_cb(nullptr, nullptr);
  esp_wifi_set_ps(s_psWas);
  s_running = false;
  logs.add(LOG_INFO, "motion: stopped");
}

// ---- sounds -----------------------------------------------------------------------------------
static const ToneStep MOVE_STEPS[] = {{1046, 90}, {0, 40}, {1568, 140}};
static const Jingle MOVE_J = {"motion", MOVE_STEPS, 3, WAVE_TRIANGLE, false};

// ---- the page ---------------------------------------------------------------------------------
class MotionView : public View {
public:
  MotionView() { tryStart(); }
  ~MotionView() override { stop(); }

  void tick() override {
    const uint32_t now = millis();
    if (!s_running) {
      if (now - _triedAt > 2000) tryStart();             // wifi may join meanwhile
    } else if (!wifi::connected()) {
      stop();
      _warn = "wifi dropped: waiting for it";
    } else {
      Frame f;
      float a[motioncore::USED];
      while (take(f)) {
        _rssi = f.rssi;
        if (motioncore::amplitudes(f.iq, motioncore::CSI_BYTES, a)) _d.frame(a, f.ms);
      }
      const uint8_t was = _d.state;
      if (_d.tick(now)) {
        if (_d.state == Detector::MOTION && was != Detector::MOTION) {
          if (_sound) jingle.play(&MOVE_J);
          logs.add(LOG_INFO, "motion: movement (level %.1f)", _d.level);
        }
      }
    }
    if (now - _drawn > 150) { _drawn = now; dirty = true; }
  }

  void draw(Canvas& g) override {
    drawHeader(g, "Motion", s_running ? "wifi sensing" : "");
    tooldraw::MotionModel m;
    const uint32_t now = millis();
    m.state = !s_running ? tooldraw::MotionModel::OFF : (uint8_t)_d.state;
    m.learned = _d.learned(now);
    m.learnLeftS = (uint32_t)((1 - m.learned) * Detector::LEARN_MS / 1000 + 0.5f);
    m.level = _d.level;
    for (int i = 0; i < 60; i++) m.hist[59 - i] = _d.histAt(i);
    m.events = _d.events;
    m.haveLast = _d.lastMotionMs != 0;
    m.lastAgoS = m.haveLast ? (now - _d.lastMotionMs) / 1000 : 0;
    m.fps = _d.fps;
    m.rssi = _rssi;
    strlcpy(m.via, wifi::ssid(), sizeof m.via);
    if (!s_running) strlcpy(m.warn, _warn.c_str(), sizeof m.warn);
    else if (_d.state == Detector::NO_SIGNAL) strlcpy(m.warn, "the router isn't answering: too far, or busy", sizeof m.warn);
    m.sound = _sound;
    m.phase = now / 1000.0f;
    tooldraw::motion(g, nav.theme(), m);
  }

  void key(char c) override {
    if (c == 'c' || c == 'C') { if (s_running) { _d.begin(millis()); nav.toast("learning the room again: keep still"); } }
    else if (c == 's' || c == 'S') { _sound = !_sound; nav.toast(_sound ? "sound on" : "sound off"); }
  }
  void press() override { key('c'); }
  bool coasts() override { return false; }

private:
  Detector _d;
  String _warn;
  int _rssi = 0;
  bool _sound = true;
  uint32_t _drawn = 0, _triedAt = 0;

  void tryStart() {
    _triedAt = millis();
    _warn = blocker();
    if (start()) { _d.begin(millis()); _warn = ""; }
    else if (!_warn.length()) _warn = "couldn't start the wifi channel data";
    dirty = true;
  }
};

void open() { nav.push(new MotionView()); }

}  // namespace motion
