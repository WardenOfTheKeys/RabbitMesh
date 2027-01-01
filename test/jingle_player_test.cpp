// The real sound player (audio_jingle.h) and the M9's real buzzer driver, on a computer: the
// player's task is a thread and time runs 20 times faster. Checks that a siren cuts a long
// ringtone off, a message cuts a game's blip off, stopping, and that the buzzer plays every note of
// the ringtones' four octaves at its right pitch.
#include <atomic>
#include <cassert>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include <algorithm>
using std::max; using std::min;
#define PI 3.14159265358979f
static const auto T0 = std::chrono::steady_clock::now();
static uint32_t micros() { return (uint32_t)(std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - T0).count() / 50); }
static uint32_t millis() { return micros() / 1000; }
static void delay(uint32_t ms) { std::this_thread::sleep_for(std::chrono::microseconds(ms * 50)); }
#define ARDUINO_STUB 1
struct TwoWire {}; static TwoWire Wire;
struct { template <class... A> void printf(const char*, A...) {} } Serial;
typedef std::recursive_mutex portMUX_TYPE;
#define portMUX_INITIALIZER_UNLOCKED {}
#define portENTER_CRITICAL(m) (m)->lock()
#define portEXIT_CRITICAL(m) (m)->unlock()
#define pdPASS 1
enum { OUTPUT, LOW, HIGH };
static std::atomic<int> tasks{0};
static int xTaskCreatePinnedToCore(void (*f)(void*), const char*, int, void* a, int, void*, int) { tasks++; std::thread([f, a] { f(a); tasks--; }).detach(); return pdPASS; }
static void vTaskDelete(void*) {}
struct Heard { uint32_t hz, at; };
static std::mutex hm; static std::vector<Heard> heard; static std::atomic<int> duty{0};
static void ledcSetup(int, int, int) {} static void ledcAttachPin(int, int) {} static void ledcDetachPin(int) {}
static void pinMode(int, int) {} static void digitalWrite(int, int) {}
static void ledcWrite(int, uint32_t d) { duty = (int)d; }
static void ledcWriteTone(int, uint32_t hz) { std::lock_guard<std::mutex> l(hm); heard.push_back({hz, millis()}); }
#define PIN_BUZZER 1
#include "jingle_under_test.h"
#include "ring_core.h"

static JinglePlayer p; static Es8311 codec;
static void quiet() { for (int i = 0; i < 4000 && (p.playing() || tasks); i++) std::this_thread::sleep_for(std::chrono::microseconds(500)); assert(!p.playing() && !tasks); }
static bool sounded(uint32_t hz) { std::lock_guard<std::mutex> l(hm); for (auto& h : heard) if (labs((long)h.hz - (long)hz) * 100 < (long)hz * 3) return true; return false; }
static void clear() { std::lock_guard<std::mutex> l(hm); heard.clear(); }

int main() {
  setvbuf(stdout, nullptr, _IOLBF, 0);
  codec.begin(); p.begin(&codec); p.setVolume(60);
  static const ToneStep LONG[] = {{440, 6000}, {494, 3000}}, SIREN[] = {{1000, 100}}, BLIP[] = {{740, 400}}, MSG[] = {{1319, 60}};
  static const Jingle L = {"long", LONG, 2, WAVE_SQUARE, false}, S = {"siren", SIREN, 1, WAVE_SQUARE, false}, B = {"blip", BLIP, 1, WAVE_TRIANGLE, false}, M = {"msg", MSG, 1, WAVE_TRIANGLE, false};
  // A siren over a ringtone: at once, not after it.
  uint32_t at = millis(); p.play(&L); delay(300); assert(p.isPlaying(&L)); p.playNow(&S); assert(p.isPlaying(&S)); quiet(); assert(sounded(1000) && !sounded(494) && millis() - at < 3000);
  // Another chime doesn't cut a ringtone off.
  clear(); p.play(&L); delay(200); p.play(&M); assert(!p.isPlaying(&M)); p.stop(&S); delay(100); assert(p.playing()); p.stop(&L); quiet(); assert(!sounded(1319) && !sounded(494));
  // A message over a game's blip; a blip never over anything.
  clear(); p.playSmall(&B); delay(120); p.play(&M); assert(p.isPlaying(&M)); quiet(); assert(sounded(1319));
  clear(); p.play(&L); delay(150); p.playSmall(&B); assert(!p.isPlaying(&B)); p.play(&M); assert(!p.isPlaying(&M)); p.stop(); quiet();
  p.stop(); p.playNow(nullptr); p.setVolume(0); p.playNow(&S); assert(!p.playing()); p.setVolume(60);
  // Hammered: starts, stops and sirens at every moment. One task at a time, and it always ends.
  srand(1);
  for (int i = 0; i < 1500; i++) { switch (rand() % 5) { case 0: p.play(&M); break; case 1: p.playNow(&S); break; case 2: p.stop(); break; case 3: p.playSmall(&B); break; default: p.stop(&S); } assert(tasks <= 2); std::this_thread::sleep_for(std::chrono::microseconds(rand() % 4000)); }
  p.stop(); quiet();
  // The amplifier's own path, on boards that have one.
  static std::atomic<int> amp{0}; p.setAmp([](bool on) { amp = on; }); clear();
  for (int i = 0; i < 300; i++) { if (rand() & 1) p.playNow(&S); else if (rand() & 1) p.play(&M); else p.stop(); std::this_thread::sleep_for(std::chrono::microseconds(rand() % 6000)); }
  quiet(); assert(!amp); p.setAmp(nullptr);
  // Every note, on the buzzer.
  int worst = 0;
  for (int o = ringcore::OCT_LOW; o <= ringcore::OCT_HIGH; o++) for (int k = 1; k <= 12; k++) {
    ringcore::Note n = {(uint8_t)k, (uint8_t)o, 3, 0};
    const int want = ringcore::hz(n);
    for (uint8_t wave : {WAVE_SQUARE, WAVE_TRIANGLE}) {
      const ToneStep one[] = {{(uint16_t)want, 160}}; const Jingle j = {"one", one, 1, wave, false};
      clear(); p.playNow(&j); quiet();
      std::lock_guard<std::mutex> l(hm);
      assert(!heard.empty());
      const int off = abs((int)heard.back().hz - want) * 1000 / want;
      if (off > 20) printf("  %s%d: wanted %d Hz, the buzzer got %u\n", ringcore::pitchName(n.pitch), o, want, heard.back().hz);
      worst = max(worst, off);
    }
  }
  printf("the buzzer's worst note is %d.%d%% off\n", worst / 10, worst % 10);
  assert(worst <= 20);
  puts("the sound player: sirens, messages and blips in the right order, every note in tune");
}
