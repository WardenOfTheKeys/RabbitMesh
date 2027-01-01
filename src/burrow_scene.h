// The rabbit and his nine scenes for the Burrow's games, the mesh rain and the Bunny signal. The
// art is packed in warren.cpp's translation unit, so what draws it is here (included at its end).
#pragma once
#include "rabbitmesh_face_draw.h"
#if RM_HANDHELD
namespace rmface {
// The theme's scene from the header down to the footer, `dark` sixteenths towards night. Into
// cache (320 x 240, the panel's byte order) when there is one, else straight to the canvas.
void backdrop(lgfx::LovyanGFX& g, const Theme& t, uint16_t* cache, int dark) {
  using namespace warrenart;
  const int id = wc::tile(t.scene);
  const uint8_t* p = scenes[id];
  uint16_t pal[32];
  for (int i = 0; i < 32; i++) pal[i] = wc::swap16(blend565(scenery[32 * id + i], wc::ink, dark));
  static uint16_t row[SW * 2];
  for (int y = wc::kTop; y < wc::kFooter; y += 2) {
    for (int x = 0; x < SW * 2;) {
      uint8_t ci;
      int n = run(p, ci);
      while (n--) { row[x++] = pal[ci]; row[x++] = pal[ci]; }
    }
    for (int k = 0; k < 2; k++) {
      if (cache) memcpy(cache + 320 * (y + k), row, sizeof row);
      else g.pushImage(0, y + k, 320, 1, (const lgfx::swap565_t*)row, lgfx::swap565_t(0xffff));
    }
  }
}
void ambient(lgfx::LovyanGFX& g, const Theme& t, uint32_t ms) { wc::ambience(g, wc::tile(t.scene), ms / 100); }
// id: a theme's rabbit whatever the theme (-1: the theme's own). mood: xpcore's 0 sleepy to 3 excited.
void figure(lgfx::LovyanGFX& g, const Theme& t, uint32_t ms, int mood, int lift, int centreX, int id) {
  const wc::State s = {0, 0, 0, ms / 100, (uint8_t)mood, "", "", {wc::kIdle, 0}};
  wc::character(g, id < 0 ? wc::tile(t.scene) : id, s, lift, false, centreX);
}
// The little 5 x 7 capitals the scenes use.
int pixels(lgfx::LovyanGFX& g, int x, int y, const char* s, uint16_t c, int scale, int edge) { return wc::type(g, x, y, s, c, scale, edge); }
}  // namespace rmface
#endif
