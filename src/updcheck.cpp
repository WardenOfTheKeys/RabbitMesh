// RabbitMesh updates: the weekly notice, and installing over WiFi (see updcheck.h).
#include "updcheck.h"
#include <HTTPClient.h>
#include "board_pins.h"   // RABBIT_DEVICE, for the User-Agent
#include <Preferences.h>
#include <Update.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>
#include <esp_image_format.h>
#include <esp_heap_caps.h>
#include <mbedtls/sha256.h>
#include <ed_25519.h>
#include "app.h"
#include "backlight.h"     // the dimmer: the screen stays on while it installs
#include "updcore.h"
#include "updfetch.h"
#include "meshclock.h"
#include "meshclock_core.h"
#include "wifidrive.h"
#include "logstore.h"
#include "netwifi.h"
#include "tls_client.h"
#include "ui.h"

#ifndef RABBITMESH_VERSION
#define RABBITMESH_VERSION "0.0.0"
#endif

extern LogStore logs;
void inwProgress(const char* what, uint32_t done, uint32_t total);   // main.cpp: the full-screen progress bar

namespace updcheck {

static const char* URL = "https://api.github.com/repos/WardenOfTheKeys/rabbitmesh/releases/latest";
static const char* WHERE = "github.com/WardenOfTheKeys/rabbitmesh";
static const char* USER_AGENT = "RabbitMesh/" RABBITMESH_VERSION " (" RABBIT_DEVICE ")";
constexpr uint32_t EVERY_S = 7UL * 24 * 3600;      // once a week
constexpr uint32_t RETRY_S = 6UL * 3600;           // after a failed try

static bool s_loaded = false, s_on = true, s_manual = false;
static uint32_t s_lastTry = 0, s_lastOk = 0;       // unix time
static char s_latest[24] = "";                     // the newest release's tag, "v0.1.1"
static char s_told[24] = "";                       // the one already announced
enum State : uint8_t { IDLE, RUNNING, DONE, FAILED };
static volatile uint8_t s_state = IDLE;
static char s_found[24] = "", s_err[64] = "";
// The newest release's update file and signature (from the check; kept, so "install" works
// after a restart without checking again).
static char s_updUrl[200] = "", s_sigUrl[200] = "";
static char s_foundUpd[200] = "", s_foundSig[200] = "";

static void load() {
  if (s_loaded) return;
  s_loaded = true;
  Preferences p;
  if (!p.begin("rm-upd", true)) return;
  s_on = p.getBool("on", true);
  s_lastTry = p.getUInt("try", 0);
  s_lastOk = p.getUInt("ok", 0);
  p.getString("latest", s_latest, sizeof s_latest);
  p.getString("told", s_told, sizeof s_told);
  p.getString("upd", s_updUrl, sizeof s_updUrl);
  p.getString("sig", s_sigUrl, sizeof s_sigUrl);
  p.end();
}
static void save() {
  Preferences p;
  if (!p.begin("rm-upd", false)) return;
  p.putBool("on", s_on);
  p.putUInt("try", s_lastTry);
  p.putUInt("ok", s_lastOk);
  p.putString("latest", s_latest);
  p.putString("told", s_told);
  p.putString("upd", s_updUrl);
  p.putString("sig", s_sigUrl);
  p.end();
}

// Is this release one to move to from what's running? (build_tag.h: test builds)
static bool isUpdate(const char* tag) {
#ifdef RM_BUILD_TAG
  return updcore::offered(tag, RABBITMESH_VERSION, true);
#else
  return updcore::offered(tag, RABBITMESH_VERSION, false);
#endif
}

// The time in GitHub's answer (its Date header) and when it came: a clock for when the internet
// time servers don't answer (tick() uses it).
static volatile uint32_t s_netTime = 0, s_netAtMs = 0;
static bool s_failed = false;                    // the last check didn't get an answer
static bool s_errDetail = false;                 // and why, for the log
static char s_detail[112] = "";

// Its own task (TLS wants a deep stack): only the network here, no log, no screen.
// A secure connection needs about 40 KB of internal RAM in one piece; with Bluetooth connected
// there's sometimes less for a moment, and the connection fails as -1 ("refused"). So it tries
// three times, a second and a half apart, and if it still can't, says how much memory there was.
static char s_tlsErr[80] = "";                   // the secure connection's own reason, when it failed
// GitHub's answer, whole, or false. HTTPClient::getString() waits for the rest with no limit when
// a connection goes quiet, and the check then said "checking..." until a restart.
static bool readBody(TlsClient& tls, int len, String& body) {
  if (len <= 0 || len > 200000 || !body.reserve(len)) return false;
  char buf[513];
  uint32_t heard = millis();
  while ((int)body.length() < len) {
    const int avail = tls.available();
    if (avail > 0) {
      const int n = tls.read((uint8_t*)buf, min(min(avail, 512), len - (int)body.length()));
      if (n > 0) { buf[n] = 0; if (!body.concat(buf, n)) return false; heard = millis(); continue; }
    }
    if (avail < 0 || !tls.connected() || millis() - heard > updfetch::STALL_MS) return false;
    delay(2);
  }
  return true;
}
static void task(void*) {
  int code = -1;
  s_tlsErr[0] = 0;
  for (int attempt = 0; attempt < 3; attempt++) {
    if (attempt) vTaskDelay(pdMS_TO_TICKS(1500));
    TlsClient tls;
    tls.setInsecure();                           // a public version number, checked for shape below
    tls.setHandshakeTimeout(20);                 // its own limit is two minutes
    HTTPClient http;
    http.setTimeout(15000);
    http.setConnectTimeout(15000);               // a phone hotspot can take more than the default 5 s
    http.setUserAgent(USER_AGENT);
    static const char* HDRS[] = {"Date"};
    http.collectHeaders(HDRS, 1);
    if (!http.begin(tls, URL)) continue;
    http.useHTTP10(true);                        // the answer in one piece, with its length
    http.addHeader("Accept", "application/vnd.github+json");
    code = http.GET();
    if (code < 0) {                              // no connection: note why, try again
      char e[64] = "";
      const int te = tls.lastError(e, sizeof e);
      if (te) snprintf(s_tlsErr, sizeof s_tlsErr, "-%04x %s", -te, e);
      else snprintf(s_tlsErr, sizeof s_tlsErr, "%s", HTTPClient::errorToString(code).c_str());
      http.end();
      continue;
    }
    const uint32_t t = updcore::httpDate(http.header("Date").c_str());
    if (t) { s_netTime = t; s_netAtMs = millis(); }
    if (code == 404) { strlcpy(s_err, "no release published yet", sizeof s_err); s_state = FAILED; }
    else if (code != 200) { snprintf(s_err, sizeof s_err, "github answered %d", code); s_state = FAILED; }
    else {
      String body;
      if (!readBody(tls, http.getSize(), body)) {   // it went quiet halfway: try again
        code = HTTPC_ERROR_READ_TIMEOUT;
        strlcpy(s_tlsErr, "the answer stopped halfway", sizeof s_tlsErr);
        tls.stop();                                // before end(), which would wait for the rest
        http.end();
        continue;
      }
      if (updcore::field(body.c_str(), "tag_name", s_found, sizeof s_found) < 0) { strlcpy(s_err, "an answer it didn't understand", sizeof s_err); s_state = FAILED; }
      else {
        // its update file and signature, if it has them (a release before WiFi updates has no signature)
        if (!updcore::asset(body.c_str(), updcore::UPDATE_SUFFIX, s_foundUpd, sizeof s_foundUpd)) s_foundUpd[0] = 0;
        if (!updcore::asset(body.c_str(), updcore::SIG_SUFFIX, s_foundSig, sizeof s_foundSig)) s_foundSig[0] = 0;
        s_state = DONE;
      }
    }
    http.end();
    break;
  }
  if (code < 0) {
    const unsigned freeK = heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024;
    const unsigned bigK = heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL) / 1024;
    if (bigK < 40) snprintf(s_err, sizeof s_err, "short of memory (%u kB): turn bluetooth off, try again", bigK);
    else snprintf(s_err, sizeof s_err, "no connection to github (%d)", code);
    s_errDetail = true;
    snprintf(s_detail, sizeof s_detail, "upd ram %u kB free, %u kB block", freeK, bigK);
    s_state = FAILED;
  }
  vTaskDelete(nullptr);
}

static void start(bool manual) {
  if (s_state == RUNNING) return;
  s_manual = manual;
  s_err[0] = s_found[0] = 0;
  s_lastTry = app::timeValid() ? (uint32_t)app::now() : 0;
  s_state = RUNNING;
  if (xTaskCreatePinnedToCore(task, "updchk", 12288, nullptr, 1, nullptr, 1) != pdPASS) {
    strlcpy(s_err, "couldn't start the check", sizeof s_err);
    s_state = FAILED;
  }
}

bool enabled() { load(); return s_on; }
void setEnabled(bool on) { load(); s_on = on; save(); }

void checkNow() {
  load();
  if (!wifi::connected()) { nav.toast("needs wifi connected to a network (settings > wifi)", 3000); return; }
  if (s_state == RUNNING) return;
  nav.toast("checking...", 1500);
  start(true);
}

// ---- installing over WiFi ----------------------------------------------------------------------
bool installable() {
  load();
  if (!s_latest[0] || !isUpdate(s_latest)) return false;
  if (!updcore::fromRelease(s_updUrl, s_latest) || !updcore::fromRelease(s_sigUrl, s_latest)) return false;
  const esp_partition_t* next = esp_ota_get_next_update_partition(nullptr);
  return next && next != esp_ota_get_running_partition();
}
String latest() { load(); return String(s_latest); }

// One release file over one connection at a time, from any offset (updfetch.h does the retrying).
struct Link {
  const char* url;
  TlsClient* tls = nullptr;
  HTTPClient* http = nullptr;
  explicit Link(const char* u) : url(u) {}
  ~Link() { close(); }
  // GitHub sends release files on to its file store. HTTPClient can follow that itself, but drops
  // the added headers when it does, Range with them, so each resume would start from the top.
  int open(uint32_t from, uint32_t& start, uint32_t& total) {
    String at = url;
    int code = -1;
    for (int hop = 0; hop < 4; hop++) {
      close();
      tls = new TlsClient;
      http = new HTTPClient;
      tls->setInsecure();              // the signature is what's trusted, not the connection
      tls->setHandshakeTimeout(20);    // its own limit is two minutes
      http->setTimeout(15000);
      http->setConnectTimeout(15000);
      http->setUserAgent(USER_AGENT);
      static const char* HDRS[] = {"Content-Range"};
      http->collectHeaders(HDRS, 1);
      if (!http->begin(*tls, at)) return -1;
      if (from) http->addHeader("Range", String("bytes=") + from + "-");
      code = http->GET();
      if (code != 301 && code != 302 && code != 303 && code != 307 && code != 308) break;
      at = http->getLocation();
      if (!at.startsWith("https://")) return -1;
    }
    start = 0;
    total = http->getSize() > 0 ? (uint32_t)http->getSize() : 0;
    if (code == 206 && !updfetch::contentRange(http->header("Content-Range").c_str(), start, total)) return -1;
    return code;
  }
  int read(uint8_t* to, size_t cap) {
    const int avail = tls->available();
    if (avail > 0) {
      const int n = tls->read(to, min((size_t)avail, cap));
      return n > 0 ? n : tls->connected() ? 0 : -1;
    }
    return avail < 0 || !tls->connected() ? -1 : 0;
  }
  void close() {
    if (tls) tls->stop();              // first: HTTPClient::end() would read out what's left
    if (http) { http->end(); delete http; http = nullptr; }
    delete tls; tls = nullptr;
  }
};
struct LinkEnv {
  uint32_t now() { return millis(); }
  // The install holds up the main loop, which is what rejoins a network that dropped: do it here.
  void wait(uint32_t ms) {
    const uint32_t t0 = millis();
    do { wifi::tick(); delay(min<uint32_t>(ms, 20)); } while (millis() - t0 < ms);
  }
  bool online() { return wifi::connected(); }
  void dropped(uint32_t got, int code) {
    dimmer.wake();
    if (wifi::connected()) logs.add(LOG_INFO, "upd broke at %lu kB (%d), %d dBm", (unsigned long)(got / 1024), code, wifi::rssi());
    else logs.add(LOG_INFO, "upd broke at %lu kB (%d), wifi lost", (unsigned long)(got / 1024), code);
  }
};
// The signature, into memory.
struct SigSink {
  uint8_t* sig;
  bool begin(uint32_t total) { return total == updcore::SIG_LEN; }
  bool write(const uint8_t* b, size_t n, uint32_t got, uint32_t) { memcpy(sig + got - n, b, n); return true; }
};
// The firmware, to the spare slot as it comes, hashed as it goes.
struct FlashSink {
  const char* title;
  const char* err = nullptr;
  bool open = false;
  mbedtls_sha256_context sha;
  explicit FlashSink(const char* t) : title(t) { mbedtls_sha256_init(&sha); mbedtls_sha256_starts(&sha, 0); }
  ~FlashSink() { mbedtls_sha256_free(&sha); }
  bool begin(uint32_t total) {
    const esp_partition_t* next = esp_ota_get_next_update_partition(nullptr);
    if (total < 100000 || !next || total > next->size) { err = "the download's size is wrong"; return false; }
    if (!Update.begin(total, U_FLASH)) { err = "couldn't start writing the update"; return false; }
    return open = true;
  }
  bool write(const uint8_t* b, size_t n, uint32_t got, uint32_t total) {
    mbedtls_sha256_update(&sha, b, n);
    if (Update.write(const_cast<uint8_t*>(b), n) != n) { err = "couldn't write the update"; return false; }
    dimmer.wake();
    inwProgress(title, got, total);
    return true;
  }
};

// Keys the "trial" state in NVS: after a WiFi update, which version it came from and what was in
// the first app slot then (its SHA-256), so the next start can tell how it went.
static void noteInstalled(const char* from) {
  Preferences p;
  if (!p.begin("rm-upd", false)) return;
  p.putString("from", from);
  p.putBool("moveback", true);
  uint8_t sha[32];
  const esp_partition_t* a0 = esp_partition_find_first(ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_OTA_0, nullptr);
  if (a0 && esp_partition_get_sha256(a0, sha) == ESP_OK) p.putBytes("slot0", sha, 32);
  p.end();
}

const char* install() {
  static char msg[64];
  load();
  if (!installable()) return "no update to install over wifi";
  if (!wifi::connected()) return "needs wifi connected to a network";
  if (app::batteryPct() < 30 && !app::pluggedIn()) return "charge it to 30% first, or plug it in";
  if (wifidrive::running()) return "stop the wifi + bt wardrive first";

  uint8_t* buf = (uint8_t*)malloc(4096);
  if (!buf) return "not enough memory to download";
  struct Tidy { uint8_t* b; ~Tidy() { free(b); wifi::fullPower(false); inwProgress(nullptr, 0, 0); } } tidy{buf};
  wifi::fullPower(true);
  LinkEnv env;
  int code = 0;
  auto why = [&](updfetch::Result r, const char* what) -> const char* {
    switch (r) {
      case updfetch::NO_ANSWER:   snprintf(msg, sizeof msg, "%s: github didn't answer (%d)", what, code); break;
      case updfetch::REFUSED:     snprintf(msg, sizeof msg, "%s: github said %d", what, code); break;
      case updfetch::INTERRUPTED: snprintf(msg, sizeof msg, "%s: wifi kept dropping, nothing changed", what); break;
      default:                    snprintf(msg, sizeof msg, "%s: not what was expected", what); break;
    }
    logs.add(LOG_WARN, "%s", msg);
    return msg;
  };

  // 1. the signature: 64 bytes, from the same release
  uint8_t sig[updcore::SIG_LEN];
  nav.busy("getting the signature...");
  {
    Link link(s_sigUrl);
    SigSink sink{sig};
    const updfetch::Result r = updfetch::pull(link, env, sink, buf, 4096, &code);
    if (r != updfetch::OK) return why(r, "signature");
  }

  // 2. the firmware, written to the spare slot as it comes, hashed as it goes. A connection that
  // breaks is picked up from the same byte; the hash covers the whole file either way.
  char title[40];
  snprintf(title, sizeof title, "updating to %s", s_latest);
  FlashSink sink(title);
  {
    Link link(s_updUrl);
    const updfetch::Result r = updfetch::pull(link, env, sink, buf, 4096, &code);
    if (r != updfetch::OK) {
      if (sink.open) Update.abort();
      if (r == updfetch::SINK_FAILED && sink.err) { logs.add(LOG_WARN, "%s", sink.err); return sink.err; }
      return why(r, "download");
    }
  }
  uint8_t digest[32];
  mbedtls_sha256_finish(&sink.sha, digest);

  // 3. only RabbitMesh's own signed firmware is switched to
  if (ed25519_verify(sig, digest, 32, updcore::RELEASE_KEY) != 1) {
    Update.abort();
    logs.add(LOG_WARN, "update %s: signature doesn't match, discarded", s_latest);
    return "not signed by rabbitmesh: nothing changed";
  }
  if (!Update.end(true)) { snprintf(msg, sizeof msg, "couldn't finish: %s", Update.errorString()); return msg; }
  noteInstalled("v" RABBITMESH_VERSION);
  logs.add(LOG_INFO, "update: installed %s over wifi, restarting", s_latest);
  nav.busy("installed - restarting");
  delay(1200);
  app::reboot();
  return "restarting";
}

// ---- after a WiFi update ---------------------------------------------------------------------------
// A new version starts on trial: the bootloader goes back to the old one if it restarts before
// the new one says it's fine. It says so once it has run TRIAL_MS, so a version that crashes at
// start, or soon after, undoes itself. (The Arduino core would otherwise say so at once.)
extern "C" bool verifyRollbackLater() { return true; }
constexpr uint32_t TRIAL_MS = 15000;

// Then it copies itself into the first app slot and starts from there next time, so the USB
// update file (flashed at 0x10000, the first slot) always replaces what runs, however it was
// last updated. Unless that slot no longer holds what was there before the update: someone has
// flashed something there by USB since, and that's what should run.
static void moveBackTask(void* arg) {
  const esp_partition_t* run = esp_ota_get_running_partition();
  const esp_partition_t* a0 = esp_partition_find_first(ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_OTA_0, nullptr);
  const char* result = "move failed";
  esp_partition_pos_t pos = {run->address, run->size};
  esp_image_metadata_t md;
  uint8_t* buf = (uint8_t*)malloc(4096);
  if (buf && a0 && esp_image_get_metadata(&pos, &md) == ESP_OK && md.image_len <= a0->size) {
    const size_t len = (md.image_len + 4095) & ~(size_t)4095;
    bool ok = esp_partition_erase_range(a0, 0, len) == ESP_OK;
    for (size_t off = 0; ok && off < len; off += 4096) {
      ok = esp_partition_read(run, off, buf, 4096) == ESP_OK && esp_partition_write(a0, off, buf, 4096) == ESP_OK;
      vTaskDelay(1);
    }
    if (ok && esp_ota_set_boot_partition(a0) == ESP_OK) result = "moved to the first slot";
  }
  free(buf);
  Preferences p;
  if (!strcmp(result, "moved to the first slot") && p.begin("rm-upd", false)) { p.putBool("moveback", false); p.end(); }
  *(const char**)arg = result;
  vTaskDelete(nullptr);
}

static void afterUpdate() {
  static uint8_t step = 0;                 // 0: trial; 1: confirmed, deciding; 2: done
  static const char* moved = nullptr;
  if (step == 2) return;
  if (step == 0) {
    if (millis() < TRIAL_MS) return;
    step = 1;
    const esp_partition_t* run = esp_ota_get_running_partition();
    esp_ota_img_states_t st;
    if (esp_ota_get_state_partition(run, &st) == ESP_OK && st == ESP_OTA_IMG_PENDING_VERIFY) {
      esp_ota_mark_app_valid_cancel_rollback();
      logs.add(LOG_INFO, "update: v%s runs fine, kept", RABBITMESH_VERSION);
      // said once: the start after the move to the first slot is on trial too, quietly
      Preferences p;
      char from[24] = "";
      if (p.begin("rm-upd", false)) { p.getString("from", from, sizeof from); p.remove("from"); p.end(); }
      if (from[0]) {
        char t[48];
        snprintf(t, sizeof t, "updated to RabbitMesh v%s", RABBITMESH_VERSION);
        nav.banner(t, (String("from ") + from + ", over wifi").c_str(), 6000, nullptr);
      }
    }
    Preferences p;
    bool moveback = false, haveWas0 = false;
    uint8_t was0[32] = {0};
    if (p.begin("rm-upd", true)) { moveback = p.getBool("moveback", false); haveWas0 = p.getBytes("slot0", was0, 32) == 32; p.end(); }
    if (!moveback) { step = 2; return; }
    const esp_partition_t* a1 = esp_partition_find_first(ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_OTA_1, nullptr);
    if (run->subtype != ESP_PARTITION_SUBTYPE_APP_OTA_1) {
      // Running from the first slot after a WiFi update: the update didn't take, and the
      // bootloader went back to this one.
      if (a1 && esp_ota_get_state_partition(a1, &st) == ESP_OK && (st == ESP_OTA_IMG_ABORTED || st == ESP_OTA_IMG_INVALID)) {
        logs.add(LOG_WARN, "update: the new version didn't start; back on v%s", RABBITMESH_VERSION);
        nav.banner("the update didn't start", (String("back on v") + RABBITMESH_VERSION + ": nothing lost").c_str(), 8000, nullptr);
      }
      if (p.begin("rm-upd", false)) { p.putBool("moveback", false); p.end(); }
      step = 2;
      return;
    }
    // Running from the second slot: has the first been flashed by USB since the update?
    const esp_partition_t* a0 = esp_partition_find_first(ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_OTA_0, nullptr);
    uint8_t now0[32];
    // (not knowing what was there counts as unchanged: never back to an old version on a guess)
    const bool same = !haveWas0 || (a0 && esp_partition_get_sha256(a0, now0) == ESP_OK && !memcmp(now0, was0, 32));
    if (a0 && !same && esp_ota_set_boot_partition(a0) == ESP_OK) {
      // a working firmware someone put there by USB: that's what they meant to run
      logs.add(LOG_INFO, "update: the first slot was flashed by usb since; starting that");
      if (p.begin("rm-upd", false)) { p.putBool("moveback", false); p.end(); }
      nav.busy("starting the firmware flashed by usb...");
      delay(1500);
      app::reboot();
      return;
    }
    if (xTaskCreatePinnedToCore(moveBackTask, "updmove", 6144, &moved, 1, nullptr, 0) != pdPASS) step = 2;
    return;
  }
  if (step == 1 && moved) {                // the copy has finished, one way or the other
    logs.add(LOG_INFO, "update: %s", moved);
    step = 2;
  }
}

String status() {
  load();
  if (s_state == RUNNING) return String("checking...");
  if (s_failed && s_err[0]) return String("check failed: ") + s_err;
  if (!s_latest[0]) return String("not checked yet");
  if (isUpdate(s_latest)) return String(s_latest) + " is out";
  return String("up to date (v" RABBITMESH_VERSION ")");
}

void tick() {
  load();
  afterUpdate();
  // GitHub's answer carried the time: use it when nothing better has set the clock (the internet
  // time servers, the GPS or by hand) and the clock is more than two minutes off.
  if (s_netAtMs) {
    const uint32_t net = s_netTime + (millis() - s_netAtMs) / 1000;
    s_netAtMs = 0;
    const uint8_t src = meshclock::source();
    const long off = (long)app::now() - (long)net;
    if (src != meshclockcore::SRC_INTERNET && src != meshclockcore::SRC_GPS && src != meshclockcore::SRC_HAND && labs(off) > 120) {
      app::setTime(net);
      meshclock::setBy(meshclockcore::SRC_INTERNET);
      logs.add(LOG_INFO, "clock set from github's answer (it was %ld s %s)", labs(off), off > 0 ? "ahead" : "behind");
    }
  }
  if (s_state == DONE || s_state == FAILED) {
    const bool ok = s_state == DONE;
    s_state = IDLE;
    s_failed = !ok;
    if (!ok) {
      logs.add(LOG_INFO, "update check: %s", s_err);
      // the log keeps 43 characters a line: the secure connection's reason, then the memory
      if (s_errDetail) { s_errDetail = false; logs.add(LOG_INFO, "upd tls %s", s_tlsErr); logs.add(LOG_INFO, "%s", s_detail); }
      if (s_manual) nav.toast(s_err, 3000);
      save();
      return;
    }
    strlcpy(s_latest, s_found, sizeof s_latest);
    strlcpy(s_updUrl, s_foundUpd, sizeof s_updUrl);
    strlcpy(s_sigUrl, s_foundSig, sizeof s_sigUrl);
    s_lastOk = s_lastTry;
    const bool isNew = isUpdate(s_latest);
    logs.add(LOG_INFO, "update check: newest is %s, this is v%s", s_latest, RABBITMESH_VERSION);
    if (isNew && (s_manual || strcmp(s_told, s_latest))) {
      strlcpy(s_told, s_latest, sizeof s_told);
      char title[48];
      snprintf(title, sizeof title, "RabbitMesh %s is out", s_latest);
      nav.banner(title, installable() ? "settings > system: install it over wifi" : (String("flash its update file from ") + WHERE).c_str(), 15000, nullptr);
    } else if (s_manual) {
      nav.toast((String("up to date (v") + RABBITMESH_VERSION + ")").c_str(), 3000);
    }
    save();
    return;
  }
  // The weekly look: on WiFi, with the clock set (to count the week by), not while one runs.
  static uint32_t lookAt = 0;
  if (lookAt && millis() - lookAt < 60000) return;
  lookAt = millis() | 1;
  if (!s_on || s_state != IDLE || !wifi::connected() || !app::timeValid()) return;
  const uint32_t now = (uint32_t)app::now();
  const uint32_t wait = s_lastOk >= s_lastTry ? EVERY_S : RETRY_S;
  if (s_lastTry && now - s_lastTry < wait) return;
  start(false);
}

}  // namespace updcheck
