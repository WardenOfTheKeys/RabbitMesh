// The M9 build's update file names (RABBIT_ASSET "m9", as platformio.ini sets it): an M9 picks
// only "-m9-update.bin" and its signature from a release that carries both boards' files, and
// finds nothing in a release that has only the T-Deck's.
#define RABBIT_ASSET "m9"
#include <cstdio>
#include <cstring>
#include "updcore.h"
using namespace updcore;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

#define DL "https://github.com/WardenOfTheKeys/RabbitMesh/releases/download/v0.4.0/"
int main() {
  const char* both =
    "{\"tag_name\": \"v0.4.0\", \"assets\": ["
    "{\"browser_download_url\": \"" DL "rabbitmesh-0.4.0-tdeck-update.bin.sig\"},"
    "{\"browser_download_url\": \"" DL "rabbitmesh-0.4.0-tdeck-update.bin\"},"
    "{\"browser_download_url\": \"" DL "rabbitmesh-0.4.0-tdeck-full.bin\"},"
    "{\"browser_download_url\": \"" DL "rabbitmesh-0.4.0-m9-full.bin\"},"
    "{\"browser_download_url\": \"" DL "rabbitmesh-0.4.0-m9-update.bin.sig\"},"
    "{\"browser_download_url\": \"" DL "rabbitmesh-0.4.0-m9-update.bin\"}]}";
  char url[256];
  CHECK(!strcmp(UPDATE_SUFFIX, "-m9-update.bin") && !strcmp(SIG_SUFFIX, "-m9-update.bin.sig"));
  CHECK(asset(both, UPDATE_SUFFIX, url, sizeof url) && !strcmp(url, DL "rabbitmesh-0.4.0-m9-update.bin"));
  CHECK(fromRelease(url, "v0.4.0"));
  CHECK(asset(both, SIG_SUFFIX, url, sizeof url) && !strcmp(url, DL "rabbitmesh-0.4.0-m9-update.bin.sig"));

  const char* tdeckOnly =
    "{\"tag_name\": \"v0.3.1\", \"assets\": ["
    "{\"browser_download_url\": \"" DL "rabbitmesh-0.3.1-tdeck-update.bin.sig\"},"
    "{\"browser_download_url\": \"" DL "rabbitmesh-0.3.1-tdeck-update.bin\"},"
    "{\"browser_download_url\": \"" DL "rabbitmesh-0.3.1-tdeck-full.bin\"}]}";
  CHECK(!asset(tdeckOnly, UPDATE_SUFFIX, url, sizeof url));
  CHECK(!asset(tdeckOnly, SIG_SUFFIX, url, sizeof url));

  printf(fails ? "updcore_m9: %d FAILED\n" : "updcore_m9: all passed\n", fails);
  return fails ? 1 : 0;
}
