// Renders the field tools' screens (tool_draw.h) with SAMPLE data. Preview only: the numbers,
// names and addresses are made up to fill the screens.
#include "themes.h"
#include "tool_draw.h"
#include "mapsym.h"
#include <cstdio>
#include <string>
#include <cstdlib>
using namespace tooldraw;

static std::string g_prefix;          // "themes/7_" when rendering one theme of many

static void save(lgfx::LovyanGFX& d, const char* stem, const Theme& t, const char* title, const char* hint = "") {
  d.fillRect(0, 0, W, 18, t.panel);
  d.setFont(&fonts::Font2); d.setTextColor(t.green);
  d.drawString("<", 6, 22); d.setTextColor(t.txt); d.drawString(title, 18, 22);
  d.setFont(&fonts::Font0); d.setTextColor(t.dim); d.drawString(hint, W - 6 - d.textWidth(hint), 27);
  d.drawFastHLine(0, BODY_Y - 1, W, t.line);
  d.setFont(&fonts::Font0); d.setTextColor(t.dim); d.drawString("9:41", W - 30, 5); d.drawString("RabbitMesh", 6, 5);
  std::string p = g_prefix + stem + ".ppm";
  FILE* f = fopen(p.c_str(), "wb");
  fprintf(f, "P6 %d %d 255\n", d.W, d.H);
  for (uint16_t c : d.px) { unsigned char rgb[3] = {(unsigned char)((c >> 11) << 3), (unsigned char)(((c >> 5) & 63) << 2), (unsigned char)((c & 31) << 3)}; fwrite(rgb, 1, 3, f); }
  fclose(f);
  p = g_prefix + stem + ".txt";
  f = fopen(p.c_str(), "w");
  for (auto& o : textOps()) fprintf(f, "%d\t%d\t%d\t%u\t%s\n", o.x, o.y, o.font, o.color, o.text.c_str());
  fclose(f);
  textOps().clear();
}
// what direction_draw.h puts in the slot, for the look
static void fakeDir(lgfx::LovyanGFX& d, const Theme& t, int y) {
  d.fillTriangle(16, y + 2, 10, y + 16, 22, y + 16, GOOD);     // as direction_draw.h draws it
  d.setFont(&fonts::Font2); d.setTextColor(GOOD); d.drawString("GO AHEAD-RIGHT", 30, y);
  d.setTextColor(t.dim); d.drawString("toward NE, +2.4 dB/10 m, up = ahead", 30, y + 18);
}

// ./render_tools            the Neon Rabbit (the default theme), as tool_*.png
// ./render_tools <id> <pre> one theme by its id, the files named <pre>tool_*
int main(int argc, char** argv) {
  LGFX d;
  Theme t;
#if RABBITMESH
  int ti = THEME_NEON;
#else
  int ti = THEME_COUNT - 1;
#endif
  if (argc > 2) { ti = atoi(argv[1]); g_prefix = argv[2]; }
  const ThemeSpec& spec = THEMES[ti];
  t.apply(d, spec.palette, spec.style); t.scene = spec.scene;
  auto clear = [&] { d.fillRect(0, 0, W, H, t.bg); };

  DriveModel dm;
  strcpy(dm.last, "12.4 mi in 0h42m: 83 mesh stops, 412 wifi, 96 bt, 3 cameras");
  clear(); drive(d, t, dm); save(d, "tool_drive_idle", t, "Drive mode");
  dm.needsMet = false; strcpy(dm.needs, "no sd card, no gps fix: 6 sats too weak, open sky helps");   // the longest it gets
  clear(); drive(d, t, dm); save(d, "tool_drive_needs", t, "Drive mode");
  dm.needsMet = true; dm.needs[0] = 0;
  dm.page = DriveModel::DRIVING; dm.meshOn = dm.wifiOn = dm.camMap = true;
  strcpy(dm.time, "0h42m"); strcpy(dm.moving, "0h37m"); strcpy(dm.dist, "12.4 mi");
  dm.stops = 83; dm.answered = 61; dm.newRep = 2; dm.wifi = 412; dm.open = 37; dm.bt = 96; dm.cams = 3;
  strcpy(dm.watch, "2 surveillance, 14 trackers, 1 drone"); dm.following = 1; dm.phase = 0.4f;
  clear(); drive(d, t, dm); save(d, "tool_drive_on", t, "Drive mode");
  dm.page = DriveModel::SUMMARY; dm.following = 0;
  strcpy(dm.files[0], "track  trip-2026-12-03-1702.gpx");
  strcpy(dm.files[1], "mesh   wardrive-2026-12-03-1702.csv");
  strcpy(dm.files[2], "wigle  wigle-2026-12-03-1702.csv");
  strcpy(dm.files[3], "watch  watch-2026-12-03.csv"); strcpy(dm.files[4], "#press: see them; upload wigle at wigle.net"); dm.nFiles = 5;
  clear(); drive(d, t, dm); save(d, "tool_drive_summary", t, "Drive summary");

  // Motion: learning, still with an earlier burst in the minute, movement now, not running
  {
    MotionModel mo;
    strcpy(mo.via, "home-net"); mo.fps = 19.6f; mo.rssi = -47;
    mo.state = MotionModel::LEARNING; mo.learned = 0.4f; mo.learnLeftS = 18; mo.phase = 0.3f;
    clear(); motion(d, t, mo); save(d, "tool_motion_learning", t, "Motion");
    for (int i = 0; i < 60; i++) mo.hist[i] = 0.25f + 0.1f * sinf(i * 1.7f) + ((i > 20 && i < 31) ? 1.1f + 0.4f * sinf(i) : 0);
    mo.state = MotionModel::STILL; mo.level = 0.3f; mo.events = 2; mo.haveLast = true; mo.lastAgoS = 29;
    clear(); motion(d, t, mo); save(d, "tool_motion_still", t, "Motion");
    for (int i = 50; i < 60; i++) mo.hist[i] = 1.3f + 0.5f * sinf(i * 0.9f);
    mo.state = MotionModel::MOTION; mo.level = 1.6f; mo.events = 3; mo.lastAgoS = 0;
    clear(); motion(d, t, mo); save(d, "tool_motion_moving", t, "Motion");
    MotionModel off;
    strcpy(off.warn, "stop the WiFi/BT wardrive first");
    clear(); motion(d, t, off); save(d, "tool_motion_off", t, "Motion");
  }
  // What a drive found: all wifi, the open ones, bluetooth
  {
    FindsModel fm;
    fm.count[0] = 412; fm.count[1] = 23; fm.count[2] = 96;
    strcpy(fm.status, "wigle-20261214-093112.csv  1840 rows");
    struct R { const char* n; const char* s; int r; bool o, b; } rs[] = {
      {"Coffee Corner Guest", "OPEN  ch 6  x3  14 Dec 09:41", -52, true, false},
      {"NETGEAR-5G-ext", "WPA2  ch 11  x1  14 Dec 09:33", -61, false, false},
      {"(hidden network)", "WPA2/3  ch 1  x2  14 Dec 09:35", -66, false, false},
      {"xfinitywifi", "OPEN  ch 1  x5  14 Dec 09:38", -71, true, false},
      {"DIRECT-7F-HP OfficeJet", "WPA2  ch 6  x1  14 Dec 09:50", -88, false, false},
    };
    for (auto& r : rs) { FindRow& f = fm.rows[fm.nRows++]; strcpy(f.name, r.n); strcpy(f.sub, r.s); f.rssi = r.r; f.open = r.o; f.weak = r.r < -85; }
    fm.sel = 0; strcpy(fm.pos, "1/412");
    clear(); finds(d, t, fm); save(d, "tool_finds_wifi", t, "Found on the drive");
    fm.list = 1; fm.nRows = 0; strcpy(fm.pos, "2/23");
    struct R2 { const char* n; const char* s; int r; } os[] = {
      {"Coffee Corner Guest", "OPEN  ch 6  x3  14 Dec 09:41", -52}, {"xfinitywifi", "OPEN  ch 1  x5  14 Dec 09:38", -71},
      {"Library-Public", "OPEN  ch 11  x2  14 Dec 10:02", -77}, {"ATT-WIFI-guest", "OPEN  ch 6  x1  14 Dec 10:11", -90}};
    for (auto& r : os) { FindRow& f = fm.rows[fm.nRows++]; strcpy(f.name, r.n); strcpy(f.sub, r.s); f.rssi = r.r; f.open = true; f.weak = r.r < -85; }
    fm.sel = 1;
    clear(); finds(d, t, fm); save(d, "tool_finds_open", t, "Found on the drive");
  }
  // RabbitMesh: the rabbit's level, its badges, its daily quests
  {
    WarrenModel wm;
    wm.level = 7; wm.xpInto = 180; wm.xpNext = 400; wm.xpTotal = 2130; wm.mood = 3;
    wm.badgeGot = 9; wm.badgeTotal = 22;
    strcpy(wm.head[0], "412 networks"); strcpy(wm.head[1], "3 cameras");
    strcpy(wm.head[2], "7 trackers"); strcpy(wm.head[3], "12.4 mi driven"); wm.nHead = 4;
    clear(); warren(d, t, wm, 0.4f); save(d, "tool_warren_rabbit", t, "RabbitMesh");

    wm.tab = 1; wm.total = 22;
    struct B { const char* n; const char* h; bool g; } bs[] = {
      {"First Sniff", "hear 10 wifi networks", true}, {"Nosy Rabbit", "hear 100 wifi networks", true},
      {"Spotted", "spot your first camera", true}, {"Not Today", "catch a tracker following you", true},
      {"Big Ears", "hear 1000 wifi networks", false}, {"Road Rabbit", "wardrive 10 miles", false}};
    for (auto& x : bs) { WarrenRow& r = wm.rows[wm.nRows++]; strcpy(r.name, x.n); strcpy(r.sub, x.h); r.got = x.g; }
    clear(); warren(d, t, wm, 0.4f); save(d, "tool_warren_badges", t, "RabbitMesh");

    wm.tab = 2; wm.nRows = 0;
    struct Q { const char* n; const char* s; const char* rt; int pct; bool g; } qs[] = {
      {"EASY \xE2\x80\x94 10 networks", "10 / 10", "+15 XP", 100, true},
      {"MED \xE2\x80\x94 3 cameras", "1 / 3", "+50 XP", 33, false},
      {"HARD \xE2\x80\x94 16000 metres", "9200 / 16000", "+150 XP", 57, false}};
    for (auto& x : qs) { WarrenRow& r = wm.rows[wm.nRows++]; r.quest = true; strcpy(r.name, x.n); strcpy(r.sub, x.s); strcpy(r.right, x.rt); r.pct = x.pct; r.got = x.g; }
    strcpy(wm.foot, "new quests each day");
    clear(); warren(d, t, wm, 0.4f); save(d, "tool_warren_quests", t, "RabbitMesh");
  }
  dm.camMap = false; strcpy(dm.time, "1h20m"); strcpy(dm.moving, "53m"); dm.cams = 0;   // no camera map: the long-time case
  clear(); drive(d, t, dm); save(d, "tool_drive_summary_nomap", t, "Drive summary");

  WatchModel wm;
  wm.n[1] = 2; wm.n[7] = 1; wm.n[2] = 14; wm.n[3] = 0; wm.n[4] = 1; wm.n[5] = 1; wm.following = 1; wm.live = true; strcpy(wm.source, "listening");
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
  strcpy(fm.what, "Flock camera signature"); fm.level = 2; strcpy(fm.mac, "xx:xx:xx:4f:a1:07"); fm.dbm = -71; fm.agoS = 2;
  fm.strength = 0.58f; strcpy(fm.verdict, "heard 40 m from a mapped camera: it fits"); fm.vLevel = 2; fm.mapped = 1204;
  strcpy(fm.near1, "nearest 0.3 km NE: Flock Safety"); strcpy(fm.near2, "faces SW  Town of Example Police");
  clear(); { int s = flock(d, t, fm); if (s >= 0) fakeDir(d, t, s); } save(d, "tool_flock", t, "Flock cameras", "press: stop listening");
  FlockModel fe; strcpy(fe.near1, "no camera map: menu > update camera map");
  clear(); flock(d, t, fe); save(d, "tool_flock_off", t, "Flock cameras", "press: listen");

  FoxModel xm; xm.mode = 2; strcpy(xm.target, "CoffeeShop-Guest  ch 6"); strcpy(xm.pos, "2/9  </>"); xm.have = xm.fresh = true;
  xm.avg = -64; xm.last = -62; xm.peak = -58; xm.level = 0.62f; xm.peakLevel = 0.71f; xm.trend = 1; xm.agoS = 1;
  clear(); { int s = fox(d, t, xm); fakeDir(d, t, s); } save(d, "tool_fox", t, "Fox hunt", "m: mode");
  FoxModel xe; strcpy(xe.target, "every packet heard  (0 so far)"); strcpy(xe.wait, "listening, pinging when quiet"); strcpy(xe.note, "quiet: pinged what's in range");
  clear(); fox(d, t, xe); save(d, "tool_fox_wait", t, "Fox hunt", "m: mode");
  WifiBtModel wb; wb.on = wb.fix = true; strcpy(wb.time, "12m03s"); strcpy(wb.gps, "GPS 9 sats");
  wb.wifiNow = 14; wb.wifiN = 412; wb.openN = 37; wb.bleNow = 8; wb.bleN = 96; wb.rows = 508; strcpy(wb.file, "wigle-1702.csv");
  strcpy(wb.notes[0], "#120 far behind you let go to make room"); wb.nNotes = 1;
  struct { uint8_t k; int r; const char* n; const char* s; } ws[] = {
    {0, -58, "CoffeeShop-Guest", "xx:xx:xx:12:9a:3c  ch 6"}, {2, -71, "Apple, no name", "xx:xx:xx:77:01:fe  (random)"},
    {1, -80, "xfinitywifi", "xx:xx:xx:40:b2:11  ch 11"}, {0, -86, "hidden network", "xx:xx:xx:0c:55:e0  ch 1"},
    {2, -90, "Tile", "xx:xx:xx:d4:20:8b  Tile tracker"}};
  for (auto& w : ws) { WbRow& r = wb.recent[wb.nRecent++]; r.kind = w.k; r.rssi = w.r; strcpy(r.name, w.n); strcpy(r.sub, w.s); }
  wb.phase = 0.4f;
  clear(); wifiBt(d, t, wb); save(d, "tool_wifibt", t, "WiFi + BT wardrive");

  MeshWdModel mw; mw.on = mw.fix = true; strcpy(mw.time, "24m10s"); strcpy(mw.gps, "GPS 11 sats");
  strcpy(mw.probe, "last stop: 3 answers"); mw.probes = 83; mw.answered = 61; mw.dead = 22; mw.newFound = 2; strcpy(mw.newName, "Dock 12");
  strcpy(mw.colour, "both ways"); strcpy(mw.file, "wardrive-1702.csv");
  struct { const char* n; float u, w; uint16_t s; } ns[] = {{"Hilltop RPT", 9.5f, 7.25f, 31}, {"Ocean View Rm", 4.0f, 6.5f, 18},
    {"WardenBase", -2.5f, 1.0f, 9}, {"Ghent Repeater", -8.75f, -4.0f, 4}, {"Dock 12", -12.0f, 0, 1}};
  for (auto& n : ns) { MwNode& x = mw.nodes[mw.nNodes++]; strcpy(x.name, n.n); x.hearsUs = n.u; x.weHear = n.w; x.hasUs = true; x.hasWe = n.w != 0;
    x.link = x.hasWe && n.w < n.u ? n.w : n.u; x.seen = n.s; }
  mw.more = 3; mw.phase = 0.4f;
  clear(); meshWd(d, t, mw); save(d, "tool_meshwd", t, "Wardrive");

  // The map with finds on it (mapview.cpp draws these over the tiles): roads, the route
  // driven, a symbol where each kind was heard, a follower's places joined, mapped cameras.
  clear();
  d.fillRect(0, BODY_Y, W, H - BODY_Y, t.panel);
  for (int y = BODY_Y + 30; y < H; y += 62) d.fillRect(0, y, W, 5, mix(t.panel, t.dim, 0.35f));
  for (int x = 40; x < W; x += 90) d.fillRect(x, BODY_Y, 5, H - BODY_Y, mix(t.panel, t.dim, 0.35f));
  for (int i = 0; i < 6; i++) { d.drawLine(20 + i * 50, 200 - i * 22, 70 + i * 50, 178 - i * 22, t.amber); d.drawLine(20 + i * 50, 201 - i * 22, 70 + i * 50, 179 - i * 22, t.amber); }
  mapsym::mappedCamera(d, t, 133, 64, 135);
  mapsym::mappedCamera(d, t, 223, 126, 270);
  mapsym::find(d, t, 60, 180, 1, false);
  mapsym::find(d, t, 200, 196, 3, false);
  mapsym::find(d, t, 290, 92, 5, false);
  mapsym::find(d, t, 262, 205, 6, false);
  mapsym::find(d, t, 30, 92, 4, false);
  { const int px[] = {84, 168, 246}, py[] = {146, 110, 70};
    for (int k = 1; k < 3; k++) { const int dx = px[k] - px[k - 1], dy = py[k] - py[k - 1], n = (abs(dx) + abs(dy)) / 6 + 1;
      for (int s2 = 0; s2 < n; s2 += 2) d.drawLine(px[k - 1] + dx * s2 / n, py[k - 1] + dy * s2 / n, px[k - 1] + dx * (s2 + 1) / n, py[k - 1] + dy * (s2 + 1) / n, BAD); }
    for (int k = 0; k < 3; k++) mapsym::find(d, t, px[k], py[k], 2, true); }
  mapsym::find(d, t, 110, 218, 2, false);
  d.fillCircle(296, 164, 7, t.white); d.fillCircle(296, 164, 5, t.blue);
  // a tapped find: a ring round it and its card at the bottom (mapview.cpp)
  d.drawCircle(168, 110, 12, t.white); d.drawCircle(168, 110, 13, t.white);
  { const char* card = "AirTag: Apple  4 min ago  FOLLOWING";
    d.setFont(&fonts::Font2); const int w = d.textWidth(card) + 20;
    d.fillRoundRect(W - w - 6, H - 24, w, 20, 10, t.panel); d.setTextColor(BAD, t.panel); d.drawString(card, W - w + 4, H - 23); }
  save(d, "tool_map_finds", t, "Map", "Watch finds shown");
  return 0;
}
