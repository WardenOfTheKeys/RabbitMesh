// RabbitMesh startup API. Board defines and display types come from ui.h.
#pragma once
#include "theme.h"
#include "build_tag.h"

#if RABBITMESH && ((defined(INW_TDECK) && INW_TDECK) || (defined(INW_M9) && INW_M9)) && SCREEN_W == 320 && SCREEN_H == 240 && !defined(RM_CLASSIC_BOOT)
#define RM_THEMED_BOOT 1
namespace rmstart {
constexpr int heroX=20, heroY=6, artH=194;
constexpr int lensX=heroX+22, lensY=heroY+58, lensW=41, lensH=9;
// If the animation task is running, call only under BootBusLock.
void paint(lgfx::LovyanGFX& g,const Theme& t);
void visor(lgfx::LovyanGFX& g,int x,int y,uint32_t ms,bool moving);
void goodbye(lgfx::LovyanGFX& g,const Theme& t,uint32_t ms,int32_t brk);
void statusLine(lgfx::LovyanGFX& g,const Theme& t,const char* version,bool ready);
}  // namespace rmstart
#else
#define RM_THEMED_BOOT 0
#endif
