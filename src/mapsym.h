// RabbitMesh: the symbols the map puts where Watch found something (where you were when it was
// heard, with a GPS fix) and where the camera map has a plate reader. A shape per kind, so they
// read without colour too, in the fixed colours Watch uses (tool_draw.h groupColor). Templates
// over the canvas, so the previews draw them as the T-Deck does (preview/render_tools.cpp).
#pragma once
#include <math.h>
#include "tool_draw.h"

namespace mapsym {
using tooldraw::mix;

// A find, centred on x, y: group as watch_core.h numbers them (1 surveillance, 2 tracker,
// 3 room check, 4 hacking, 5 drone, 6 skimmer). follow: a tracker that may be following you
// gets a red ring round it.
template <class G>
inline void find(G& g, const Theme& t, int x, int y, uint8_t group, bool follow) {
  const uint16_t c = follow ? tooldraw::BAD : tooldraw::groupColor(t, group);
  const uint16_t k = t.bg;                                    // the outline: it shows on any tile
  switch (group) {
    case 1:                                                   // surveillance: a camera
      g.fillRect(x - 5, y - 4, 9, 8, k);
      g.fillTriangle(x + 3, y, x + 7, y - 4, x + 7, y + 4, k);
      g.fillRect(x - 4, y - 3, 7, 6, c);
      g.fillTriangle(x + 3, y, x + 6, y - 3, x + 6, y + 3, c);
      break;
    case 2:                                                   // tracker: a tag, a dot in a ring
      g.fillCircle(x, y, 6, k);
      g.drawCircle(x, y, 5, c);
      g.drawCircle(x, y, 4, c);
      g.fillCircle(x, y, 2, c);
      break;
    case 3:                                                   // room check: an eye
      g.fillEllipse(x, y, 7, 5, k);
      g.fillEllipse(x, y, 6, 4, c);
      g.fillCircle(x, y, 2, k);
      break;
    case 4: case 6:                                           // hacking, a skimmer: a warning triangle
      g.fillTriangle(x, y - 7, x - 7, y + 5, x + 7, y + 5, k);
      g.fillTriangle(x, y - 5, x - 5, y + 4, x + 5, y + 4, c);
      g.drawFastVLine(x, y - 2, 4, k);
      g.drawPixel(x, y + 3, k);
      break;
    case 5:                                                   // drone: four rotors
      g.fillRect(x - 6, y - 6, 13, 13, k);
      g.drawLine(x - 4, y - 4, x + 4, y + 4, c);
      g.drawLine(x - 4, y + 4, x + 4, y - 4, c);
      g.fillCircle(x - 4, y - 4, 2, c); g.fillCircle(x + 4, y - 4, 2, c);
      g.fillCircle(x - 4, y + 4, 2, c); g.fillCircle(x + 4, y + 4, 2, c);
      break;
    case 7:                                                   // sound sensor: a microphone on a stand
      g.fillRoundRect(x - 4, y - 7, 9, 15, 3, k);
      g.fillRoundRect(x - 2, y - 6, 5, 8, 2, c);
      g.drawFastVLine(x, y + 3, 3, c);
      g.drawFastHLine(x - 3, y + 6, 7, c);
      break;
    default:
      g.fillCircle(x, y, 4, k);
      g.fillCircle(x, y, 3, c);
      break;
  }
  if (follow) { g.drawCircle(x, y, 9, tooldraw::BAD); g.drawCircle(x, y, 10, tooldraw::BAD); }
}

// A plate reader from the camera map: a hollow camera, and a line the way it faces (dir in
// degrees, -1 not mapped).
template <class G>
inline void mappedCamera(G& g, const Theme& t, int x, int y, int dir) {
  const uint16_t c = tooldraw::rgb565(0xFF9A2E);              // surveillance orange
  if (dir >= 0) {
    const float a = dir * 0.0174533f;
    const int ex = x + (int)lroundf(sinf(a) * 14), ey = y - (int)lroundf(cosf(a) * 14);
    g.drawLine(x, y, ex, ey, t.bg);
    g.drawLine(x + 1, y, ex + 1, ey, c);
  }
  g.fillRect(x - 5, y - 4, 9, 8, t.bg);
  g.drawRect(x - 4, y - 3, 7, 6, c);
  g.fillCircle(x - 1, y, 1, c);
}

// The key, for a corner of the map or the Watch menu: one row of each.
inline const char* groupWord(uint8_t group) {
  static const char* const W[] = {"", "camera", "tracker", "room check", "hacking tool", "drone", "serial module"};
  return group < 7 ? W[group] : "";
}

}  // namespace mapsym
