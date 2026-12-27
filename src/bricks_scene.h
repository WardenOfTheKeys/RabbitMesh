// Keep the packed art in the same translation unit as the lock screen.
// During play, distant scenery stays well below the brightness of a packet.
#pragma once
#include "rabbitmesh_face_draw.h"
#if RM_HANDHELD
namespace rmface {
void arena(lgfx::LovyanGFX& g, const Theme& t, uint16_t* cache, bool cover) {
  using namespace warrenart;
  const int id=wc::tile(t.scene);
  const uint8_t* data=scenes[id];
  const uint16_t night=blend565(t.bg,rgb(0x060419),9);
  static uint16_t scan[320];
  uint16_t tones[17][32];
  for(int k=0;k<=16;k++)for(int j=0;j<32;j++)
    tones[k][j]=wc::swap16(blend565(night,scenery[id*32+j],k));
  auto send=[&](int y){
    if(cache)memcpy(cache+320*y,scan,sizeof scan);
    else g.pushImage(0,y,320,1,(const lgfx::swap565_t*)scan,lgfx::swap565_t(0xffff));
  };
  for(auto& px:scan)px=wc::swap16(night);
  const int top=cover?15:64;
  const int height=cover?204:156;
  for(int y=0;y<top;y++)send(y);
  for(int r=0;r<SH;r++){
    const int y0=top+height*r/SH, end=top+height*(r+1)/SH;
    for(int x=0;x<SW;){
      uint8_t index;
      int n=run(data,index);
      while(n--){
        int k;
        if(cover){
          k=x<61?4:x>=109?16:4+(x-61)/4;
          if(r>=53 && r<70 && x<100)k=k>6?6:k;
          if(r>73 && x<103)k+=(r-73)/5;
          if(k>16)k=16;
        }else{
          int side=x<SW/2?x:SW-1-x;
          k=side<33?10-side/8:6;
          if(id==4 || id==7)k=(k*3+2)/4;
          if(r<24)k=k*r/24;
          if(r>80)k=1+(k-1)*(100-r)/20;
        }
        scan[x*2]=scan[x*2+1]=tones[k][index];
        ++x;
      }
    }
    for(int y=y0;y<end;y++)send(y);
  }
  for(auto& px:scan)px=wc::swap16(night);
  for(int y=top+height;y<240;y++)send(y);
}
void hostRabbit(lgfx::LovyanGFX&g, const Theme&t,uint32_t ms) {
  const int id=wc::tile(t.scene);
  wc::ambience(g,id,ms/100);
  const wc::State state={0,0,0,ms/100+6,1,"","",{wc::kIdle,0}};
  wc::character(g,id,state,0,false,256);
}
} // namespace rmface
#endif
