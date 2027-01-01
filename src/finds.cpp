// RabbitMesh: what a drive found (see finds.h).
#include "finds.h"
#include "finds_core.h"
#include "btmaker_core.h"
#include "tool_draw.h"
#include "dataio.h"
#include "regional.h"
#include "watch.h"
#include "logstore.h"
#include "ui.h"
#include <SD.h>
#include <vector>
#include <time.h>
#include <esp_heap_caps.h>

extern LogStore logs;

namespace finds {

using findscore::Find;

// Up to 6000 addresses in PSRAM (about half a megabyte): a long drive through a city. Without
// PSRAM, a few hundred.
static constexpr uint32_t CAP_PSRAM = 6000, CAP_SMALL = 400;

static String nameOf(const Find& e) {
  char b[40];
  if (e.kind == findscore::BLE) btmaker::describe(b, sizeof b, e.name, e.mfgr);
  else snprintf(b, sizeof b, "%s", e.name[0] ? e.name : "(hidden network)");
  return String(b);
}
static String macOf(const Find& e) {
  char m[18];
  snprintf(m, sizeof m, "%02x:%02x:%02x:%02x:%02x:%02x", e.mac[0], e.mac[1], e.mac[2], e.mac[3], e.mac[4], e.mac[5]);
  return String(m);
}
// The first time it was logged, in local time ("14 Dec 15:31"); the file's UTC as it is if it won't parse.
static String whenOf(const Find& e) {
  int64_t t;
  if (!findscore::epochOf(e.first, t)) return String(e.first);
  const time_t lt = (time_t)(t + (int64_t)regional::offsetMin((uint32_t)t) * 60);
  struct tm tm;
  gmtime_r(&lt, &tm);
  char b[24];
  strftime(b, sizeof b, "%d %b %H:%M", &tm);
  return String(b);
}

// Everything the log knows about one, as a page of lines.
static void detail(const Find& e) {
  static std::vector<String> lines;
  static String title;
  lines.clear();
  const bool ble = e.kind == findscore::BLE;
  title = ble ? "Bluetooth device" : "WiFi network";
  lines.push_back(nameOf(e));
  if (!ble) lines.push_back(String("lock  ") + findscore::secWords(e.sec));
  lines.push_back(String("address  ") + macOf(e));
  if (ble && (e.mac[0] & 0xC0) == 0x40) lines.push_back("#a random address: phones change it often");
  if (!ble) {
    char b[32];
    const int f = e.ch >= 1 && e.ch <= 13 ? 2407 + 5 * e.ch : e.ch == 14 ? 2484 : 0;
    if (f) snprintf(b, sizeof b, "channel  %u (%d MHz)", e.ch, f); else snprintf(b, sizeof b, "channel  %u", e.ch);
    lines.push_back(b);
  }
  lines.push_back(String("best signal  ") + e.best + " dBm");
  lines.push_back(String("logged  ") + e.rows + (e.rows == 1 ? " time" : " times"));
  lines.push_back(String("first seen  ") + whenOf(e));
  if (e.lat || e.lon) {
    char b[48];
    snprintf(b, sizeof b, "strongest at  %.5f, %.5f", e.lat, e.lon);
    lines.push_back(b);
  }
  if (ble && e.name[0] && e.mfgr >= 0) {
    char mk[40];
    btmaker::describe(mk, sizeof mk, "", e.mfgr, true);
    lines.push_back(String("maker  ") + mk);
  }
  const char* what = watch::labelFor(e.mac, ble);
  if (what) lines.push_back(String("watch  ") + what);
  if (!ble && e.sec == findscore::OPEN) lines.push_back("#anyone can join it: don't send anything private");
  nav.push(new TextPageView(title, [](std::vector<String>& out) { out = lines; }, 60000));
}

class FindsView : public View {
public:
  FindsView(const char* path, const char* title) : _path(path), _title(title) {
    _cap = CAP_PSRAM;
    _store = (Find*)heap_caps_malloc(sizeof(Find) * _cap, MALLOC_CAP_SPIRAM);
    if (!_store) { _cap = CAP_SMALL; _store = (Find*)malloc(sizeof(Find) * _cap); }
    _idxCap = 1;
    while (_idxCap < _cap * 2) _idxCap <<= 1;
    _idx = (uint16_t*)heap_caps_malloc(sizeof(uint16_t) * _idxCap, MALLOC_CAP_SPIRAM);
    if (!_idx) _idx = (uint16_t*)malloc(sizeof(uint16_t) * _idxCap);
    if (!_store || !_idx) { _err = "not enough memory"; return; }
    _t.begin(_store, _cap, _idx, _idxCap);
    if (!sdMount()) { _err = "no sd card"; return; }
    _f = SD.open(_path.c_str(), FILE_READ);
    if (!_f) { _err = "can't open the log"; return; }
    _size = _f.size();
    _reading = true;
  }
  // A table already built in memory (the wardrive's live session): no file, no allocation.
  FindsView(const findscore::Finds* ext, const char* title, uint32_t from, uint32_t to) : _title(title), _live(true), _src(ext), _from(from), _to(to) {
    buildLists();
  }
  ~FindsView() override {
    if (_f) _f.close();
    free(_store);
    free(_idx);
  }

  // A little of the file each loop, so the mesh and the screen carry on while a big log is read.
  void tick() override {
    if (!_reading) return;
    const uint32_t t0 = millis();
    char buf[320];
    while (_f.available() && millis() - t0 < 25) {
      const size_t n = _f.readBytesUntil('\n', buf, sizeof buf - 1);
      buf[n] = 0;
      _t.line(buf);
    }
    _done = _f.position();
    if (!_f.available()) {
      _f.close();
      _reading = false;
      buildLists();
      logs.add(LOG_INFO, "finds: %s: %lu wifi (%lu open), %lu bt from %lu rows", _path.c_str(), (unsigned long)_t.wifi,
               (unsigned long)_t.open, (unsigned long)_t.ble, (unsigned long)_t.rows);
    }
    if (millis() - _drawn > 300 || !_reading) { _drawn = millis(); dirty = true; }
  }

  void draw(Canvas& g) override {
    drawHeader(g, _title.c_str(), "");
    tooldraw::FindsModel m;
    m.list = _list;
    if (_live) for (uint8_t k = 0; k < findscore::L_COUNT; k++) m.count[k] = _lists[k].size();   // what the lists hold
    else { m.count[0] = _src->wifi; m.count[1] = _src->open; m.count[2] = _src->ble; }
    const char* file = strrchr(_path.c_str(), '/');
    file = file ? file + 1 : _path.c_str();
    if (_err.length()) snprintf(m.status, sizeof m.status, "%s", _err.c_str());
    else if (_reading) snprintf(m.status, sizeof m.status, "reading... %lu%%  %lu rows", (unsigned long)(_size ? _done * 100 / _size : 0), (unsigned long)_t.rows);
    else if (_live) snprintf(m.status, sizeof m.status, "%s  %lu wifi  %lu bt", _to == UINT32_MAX ? "heard this run" : "new on this drive", (unsigned long)m.count[0], (unsigned long)m.count[2]);
    else if (_src->full) snprintf(m.status, sizeof m.status, "%s  first %lu shown", file, (unsigned long)_src->n);
    else snprintf(m.status, sizeof m.status, "%s  %lu rows", file, (unsigned long)_src->rows);
    const std::vector<uint16_t>& l = _lists[_list];
    if (!_reading && !_err.length()) {
      if (!l.empty()) snprintf(m.pos, sizeof m.pos, "%d/%u", _sel + 1, (unsigned)l.size());
      for (int i = 0; i < tooldraw::FINDS_ROWS && _first + i < (int)l.size(); i++) {
        const Find& e = _src->f[l[_first + i]];
        tooldraw::FindRow& r = m.rows[m.nRows++];
        strlcpy(r.name, nameOf(e).c_str(), sizeof r.name);
        r.rssi = e.best;
        r.weak = e.best < -85;
        r.ble = e.kind == findscore::BLE;
        r.open = !r.ble && e.sec == findscore::OPEN;
        const String w = whenOf(e);
        if (r.ble) snprintf(r.sub, sizeof r.sub, "%s  x%u  %s", macOf(e).c_str(), e.rows, w.c_str());
        else snprintf(r.sub, sizeof r.sub, "%s  ch %u  x%u  %s", findscore::secName(e.sec), e.ch, e.rows, w.c_str());
      }
      m.sel = _sel - _first;
    }
    static const char* EMPTY[] = {"no wifi networks heard", "no open networks: all locked", "no bluetooth devices heard"};
    strlcpy(m.empty, _err.length() ? "" : _reading ? "reading the log..." : EMPTY[_list], sizeof m.empty);
    tooldraw::drawName = drawUtf8;
    tooldraw::finds(g, nav.theme(), m);
  }

  void rotate(int d) override { select(_sel + d); }
  bool roll(int dx, int dy) override {
    if (dx) setList((_list + (dx > 0 ? 1 : 2)) % 3);
    if (dy) select(_sel + dy);
    return true;
  }
  void key(char c) override {
    if (c == 'm' || c == 'M') setList((_list + 1) % 3);
    else if (c == 'w' || c == 'W') setList(0);
    else if (c == 'o' || c == 'O') setList(1);
    else if (c == 'b' || c == 'B') setList(2);
  }
  void press() override {
    const std::vector<uint16_t>& l = _lists[_list];
    if (_sel >= 0 && _sel < (int)l.size()) detail(_src->f[l[_sel]]);
  }
  bool touch(const TouchEvent& e) override {
    if (e.type != TouchEvent::Tap) return false;
#if RM_TOOLS_UI
    if(rabbitScene(nav.theme().scene)){
      const int tab=rmtools::tabHit(e.x,e.y);
      if(tab>=0){setList(tab);return true;}
      const int row=rmtools::rowHit(e.x,e.y);
      if(row<0 || _reading || _err.length())return false;
      const int i=_first+row;
      if(i>=(int)_lists[_list].size())return false;
      if(i==_sel)press();else select(i);
      return true;
    }
#endif
    if (e.y >= L::BODY_Y && e.y < L::BODY_Y + 22) { setList(constrain(e.x / (L::W / 3), 0, 2)); return true; }
    if (e.y >= tooldraw::FINDS_ROW_Y) {
      const int i = _first + (e.y - tooldraw::FINDS_ROW_Y) / tooldraw::FINDS_ROW_H;
      if (i < (int)_lists[_list].size()) { if (i == _sel) press(); else select(i); }
      return true;
    }
    return false;
  }
  bool coasts() override { return false; }

private:
  String _path, _title, _err;
  File _f;
  uint32_t _size = 0, _done = 0, _drawn = 0;
  bool _reading = false, _live = false;
  Find* _store = nullptr;
  uint16_t* _idx = nullptr;
  uint32_t _cap = 0, _idxCap = 0;
  findscore::Finds _t;                           // the table when reading a file
  const findscore::Finds* _src = &_t;            // what the view reads (a file's _t, or a live table)
  std::vector<uint16_t> _lists[findscore::L_COUNT];
  uint32_t _from = 0, _to = UINT32_MAX;          // the part of the table to show
  uint8_t _list = 0;
  int _sel = 0, _first = 0;

  void buildLists() {
    for (uint8_t l = 0; l < findscore::L_COUNT; l++) {
      _lists[l].resize(_src->n);
      _lists[l].resize(findscore::build(*_src, l, _lists[l].data(), _src->n, _from, _to));
    }
    if (_lists[0].empty() && !_lists[2].empty()) _list = 2;   // only bluetooth: open on that tab
  }
  void setList(int l) { _list = (uint8_t)l; _sel = _first = 0; dirty = true; }
  void select(int i) {
    const int n = (int)_lists[_list].size();
    if (!n) return;
    _sel = constrain(i, 0, n - 1);
    if (_sel < _first) _first = _sel;
    if (_sel >= _first + tooldraw::FINDS_ROWS) _first = _sel - tooldraw::FINDS_ROWS + 1;
    dirty = true;
  }
};

void open(const char* path, const char* title) {
  if (!path || !path[0]) { nav.toast("no wifi/bt log: it needs an sd card and a gps fix", 3000); return; }
  nav.push(new FindsView(path, title));
}

void open(const findscore::Finds* table, const char* title, uint32_t from, uint32_t to) {
  if (!table || !table->n) { nav.toast("nothing heard yet: start scanning first", 3000); return; }
  nav.push(new FindsView(table, title, from, to));
}

}  // namespace finds
