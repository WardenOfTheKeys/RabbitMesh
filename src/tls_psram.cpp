// RabbitMesh: the TLS library's memory in PSRAM.
//
// A secure connection (HTTPS: the update check and download, map tiles, the camera map) needs
// about 40 KB for mbedTLS, and this build had it take internal RAM, of which RabbitMesh's code,
// WiFi and the Bluetooth stack leave little: on a T-Deck on a phone hotspot (2026-11-29) every
// HTTPS connection failed as -1 ("refused"), Bluetooth off or not, while the internet time (no
// TLS) worked. The T-Deck has 8 MB of PSRAM. mbedTLS is built with MBEDTLS_PLATFORM_MEMORY and no
// fixed allocator, so its allocations can be pointed there, before anything uses it: what ESP-IDF's
// own "external memory" setting for mbedTLS does. Internal RAM is still used if PSRAM is ever full.
#include <esp_heap_caps.h>
#include <mbedtls/platform.h>

static void* tlsCalloc(size_t n, size_t size) {
  void* p = heap_caps_calloc(n, size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  return p ? p : heap_caps_calloc(n, size, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
}
static void tlsFree(void* p) { heap_caps_free(p); }

// Set while the firmware starts, before setup(): only a pointer is stored here; the first
// allocation comes with the first secure connection, long after PSRAM is up.
static struct TlsPsram {
  TlsPsram() { mbedtls_platform_set_calloc_free(tlsCalloc, tlsFree); }
} s_tlsPsram;
