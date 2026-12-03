// Renders the field tools' screens (tool_draw.h) with SAMPLE data. Preview only: the numbers,
// names and addresses are made up to fill the screens.
#include "themes.h"
#include "tool_draw.h"
#include <cstdio>
#include <string>
using namespace tooldraw;

static void save(lgfx::LovyanGFX& d, const char* stem, const Theme& t, const char* title, const char* hint = "") {
  d.fillRect(0, 0, W, 18, t.panel);
  d.setFont(&fonts::Font2); d.setTextColor(t.green);
  d.drawString("<", 6, 22); d.setTextColor(t.txt); d.drawString(title, 18, 22);
  d.setFont(&fonts::Font0); d.setTextColor(t.dim); d.drawString(hint, W - 6 - d.textWidth(hint), 27);
  d.drawFastHLine(0, BODY_Y - 1, W, t.line);
  d.setFont(&fonts::Font0); d.setTextColor(t.dim); d.drawString("9:41", W - 30, 5); d.drawString("RabbitMesh", 6, 5);
  std::string p = std::string(stem) + ".ppm";
  FILE* f = fopen(p.c_str(), "wb");
  fprintf(f, "P6 %d %d 255\n", d.W, d.H);
  for (uint16_t c : d.px) { unsigned char rgb[3] = {(unsigned char)((c >> 11) << 3), (unsigned char)(((c >> 5) & 63) << 2), (unsigned char)((c & 31) << 3)}; fwrite(rgb, 1, 3, f); }
  fclose(f);
  p = std::string(stem) + ".txt";
  f = fopen(p.c_str(), "w");
  for (auto& o : textOps()) fprintf(f, "%d\t%d\t%d\t%u\t%s\n", o.x, o.y, o.font, o.color, o.text.c_str());
  fclose(f);
  textOps().clear();
}
// what direction_draw.h puts in the slot, for the look
static void fakeDir(lgfx::LovyanGFX& d, const Theme& t, int y) {
  d.fillTriangle(16, y + 2, 10, y + 16, 22, y + 16, t.green);
  d.setFont(&fonts::Font2); d.setTextColor(t.green); d.drawString("GO AHEAD-RIGHT", 30, y);
  d.setTextColor(t.dim); d.drawString("toward NE, +2.4 dB/10 m, up = ahead", 30, y + 18);
}

int main() {
  LGFX d;
  Theme t;
  const ThemeSpec& spec = THEMES[THEME_COUNT - 1];
  t.apply(d, spec.palette, spec.style); t.scene = spec.scene;
  auto clear = [&] { d.fillRect(0, 0, W, H, t.bg); };

  DriveModel dm;
  strcpy(dm.last, "12.4 mi in 0h42m: 83 mesh stops, 412 wifi, 96 bt, 3 cameras");
  clear(); drive(d, t, dm); save(d, "tool_drive_idle", t, "Drive mode");
  dm.page = DriveModel::DRIVING; dm.meshOn = dm.wifiOn = dm.camMap = true;
  strcpy(dm.time, "0h42m"); strcpy(dm.moving, "0h37m"); strcpy(dm.dist, "12.4 mi"); strcpy(dm.top, "48 mph");
  dm.stops = 83; dm.answered = 61; dm.newRep = 2; dm.wifi = 412; dm.open = 37; dm.bt = 96; dm.cams = 3;
  strcpy(dm.watch, "2 surveillance, 14 trackers, 1 drone"); dm.following = 1; dm.phase = 0.4f;
  clear(); drive(d, t, dm); save(d, "tool_drive_on", t, "Drive mode");
  dm.page = DriveModel::SUMMARY; dm.following = 0;
  strcpy(dm.files[0], "track  trip-2026-12-03-1702.gpx");
  strcpy(dm.files[1], "mesh   wardrive-2026-12-03-1702.csv");
  strcpy(dm.files[2], "wigle  wigle-2026-12-03-1702.csv");
  strcpy(dm.files[3], "watch  watch-2026-12-03.csv"); strcpy(dm.files[4], "#upload the wigle file at wigle.net"); dm.nFiles = 5;
  clear(); drive(d, t, dm); save(d, "tool_drive_summary", t, "Drive summary");

  WatchModel wm;
  wm.n[1] = 2; wm.n[2] = 14; wm.n[3] = 0; wm.n[4] = 1; wm.n[5] = 1; wm.following = 1; wm.live = true; strcpy(wm.source, "listening");
  struct R { const char* k; const char* s; uint8_t g; int r; uint32_t a; bool f, mine; } rs[] = {
    {"AirTag", "separated from its owner", 2, -61, 2, true, false}, {"Flock camera", "probe, 40 m", 1, -70, 4, false, false},
    {"Tile", "", 2, -83, 11, false, false}, {"Flipper Zero", "Flipper Kx9", 4, -77, 25, false, false},
    {"DJI drone", "remote id", 5, -88, 48, false, false}, {"Body camera", "Axon", 1, -92, 130, false, false},
    {"SmartTag", "yours", 2, -50, 1, false, true}};
  for (auto& r : rs) { WatchRow& w = wm.rows[wm.nRows++]; strcpy(w.kind, r.k); strcpy(w.sub, r.s); w.group = r.g; w.rssi = r.r; w.agoS = r.a; w.follow = r.f; w.mine = r.mine; }
  wm.sel = 1;
  clear(); watchLive(d, t, wm); save(d, "tool_watch", t, "Watch", "press: details");
  WatchModel we; strcpy(we.source, "not listening");
  clear(); watchLive(d, t, we); save(d, "tool_watch_empty", t, "Watch", "press: details");

  SkimModel sm; sm.secs = 9;
  clear(); skimmer(d, t, sm); save(d, "tool_skim_listen", t, "Skimmer check", "press: details");
  sm.secs = 34; sm.n = 2; sm.rows[0] = {-52, 2, "HC-05"}; sm.rows[1] = {-80, 0, "ESP32 hotspot"};
  clear(); skimmer(d, t, sm); save(d, "tool_skim_here", t, "Skimmer check", "press: details");
  SkimModel sc; sc.secs = 41;
  clear(); skimmer(d, t, sc); save(d, "tool_skim_clear", t, "Skimmer check", "press: details");

  FlockModel fm; fm.listening = fm.wifi = true; fm.ch = 6; fm.heard = 23; fm.camLike = 2; fm.target = true;
  strcpy(fm.what, "Flock camera: probe request"); fm.level = 2; strcpy(fm.mac, "xx:xx:xx:4f:a1:07"); fm.dbm = -71; fm.agoS = 2;
  fm.strength = 0.58f; strcpy(fm.verdict, "CONFIRMED: mapped camera 40 m away"); fm.vLevel = 2; fm.mapped = 1204;
  strcpy(fm.near1, "nearest 0.3 km NE: Flock Safety"); strcpy(fm.near2, "faces SW  Town of Example Police");
  clear(); { int s = flock(d, t, fm); if (s >= 0) fakeDir(d, t, s); } save(d, "tool_flock", t, "Flock cameras", "press: stop listening");
  FlockModel fe; strcpy(fe.near1, "no camera map: menu > update camera map");
  clear(); flock(d, t, fe); save(d, "tool_flock_off", t, "Flock cameras", "press: listen");

  FoxModel xm; xm.mode = 2; strcpy(xm.target, "CoffeeShop-Guest  ch 6"); strcpy(xm.pos, "2/9  </>"); xm.have = xm.fresh = true;
  xm.avg = -64; xm.last = -62; xm.peak = -58; xm.level = 0.62f; xm.peakLevel = 0.71f; xm.trend = 1; xm.agoS = 1;
  clear(); { int s = fox(d, t, xm); fakeDir(d, t, s); } save(d, "tool_fox", t, "Fox hunt", "m: mode");
  FoxModel xe; strcpy(xe.target, "every packet heard  (0 so far)"); strcpy(xe.wait, "waiting for a packet");
  clear(); fox(d, t, xe); save(d, "tool_fox_wait", t, "Fox hunt", "m: mode");
  return 0;
}
