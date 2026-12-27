// The two handhelds share a single front-facing character. No device drivers here.
#pragma once
#include "theme.h"
#if RABBITMESH && ((defined(INW_TDECK) && INW_TDECK) || (defined(INW_M9) && INW_M9)) && SCREEN_W == 320 && SCREEN_H == 240
#define RM_HANDHELD 1
#else
#define RM_HANDHELD 0
#endif
#if RM_HANDHELD
namespace rmface {
struct Lock {
  const char* clock;
  const char* date;
  const char* line;
  const char* quip;
  uint32_t ms;
  uint16_t unread;
  int typed,hop;
  bool radio,signalLeft,tired,blink,smile,dizzy,mouth,birthday,restricted,toast;
};
inline bool hit(int x,int y) {return x>=106 && x<214 && y>=18 && y<214;}
void lock(lgfx::LovyanGFX&,const Theme&,const Lock&);
void portrait(lgfx::LovyanGFX&,const Theme&,int x,int y,int w,int h,uint32_t ms);
void wallpaper(lgfx::LovyanGFX&,const Theme&,int y,int h);
void skyline(lgfx::LovyanGFX&,const Theme&,int top,int h,int fadeLeft,int fadeRight,uint16_t night);
} // namespace rmface
#endif
