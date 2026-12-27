// Visual primitives shared by conversation, compact log and composer.
// Keep the two-byte emoji indices atomic during wrapping and caret movement.
#pragma once
#if RM_SYSTEM_UI
namespace rmmsg {
using namespace rmtools;
inline int stride(const char* s){
  return (*s==1||*s==2) && s[1]?2:1;
}
inline int measureOne(Canvas& g,const char*s){
  if(stride(s)==2)return 17;
  if(!chatSize())return advance(Head,*s);
  char ch[2]={*s,0};return g.textWidth(ch);
}
inline int width(Canvas&g,const char* s,int n=-1){
  int w=0;
  for(int i=0;(n<0 || i<n) && s[i];i+=stride(s+i))w+=measureOne(g,s+i);
  return w;
}
// Use the same rendering path to measure and paint each glyph. The installed
// 18 and 24 px typefaces continue to handle larger accessibility settings.
inline void writeLine(Canvas&g,int x,int y,int w,int lh,const char*s,int n,C c,C bg){
  int end=x+w;
  g.setTextColor(c,bg);
  for(int i=0;i<n && s[i];){
    const int inc=stride(s+i),cw=measureOne(g,s+i);
    if(x+cw>end)break;
    if(inc==2){
      int index=(uint8_t)s[i+1]+(s[i]==1?-1:253);
      drawEmojiGlyph(g,index,x,y+(lh-16)/2,1);
    }else if(s[i]!=' ' && s[i]!='\n'){
      char ch[2]={s[i],0};
      if(!chatSize())type(g,x,y+(lh-11)/2,cw,Head,ch,c,bg);
      else g.drawString(ch,x,y+(lh-g.fontHeight())/2);
    }
    x+=cw;i+=inc;
  }
}
struct Lines {
  uint8_t start[200],bytes[200];
  int n=0,widest=0;
  Lines(Canvas&g,const char*s,int room){
    int pos=0;
    while(s[pos] && n<200){
      int first=pos,width=0,space=-1,atSpace=0;
      while(s[pos] && s[pos]!='\n'){
        int w=measureOne(g,s+pos);
        if(width+w>room && pos>first)break;
        if(s[pos]==' ' && pos!=first){space=pos;atSpace=width;}
        pos+=stride(s+pos);width+=w;
      }
      if(s[pos] && s[pos]!='\n' && s[pos]!=' ' && space>first){pos=space;width=atSpace;}
      start[n]=(uint8_t)first;
      bytes[n++]=(uint8_t)(pos-first);
      widest=hi(widest,width);
      if(s[pos]==' ' || s[pos]=='\n')pos++;
    }
    if(!n){start[0]=bytes[0]=0;n=1;}
  }
};
inline void heading(Canvas&g,const Theme&t,int kind,const char*title,const char*sub,int behind,
                    int page,int pages){
  const Ink p(t);
  g.fillRect(0,18,320,32,p.bar);
  int x=keypad?7:29;
  if(!keypad)mark(g,6,26,Back,p.accent,p.bar);
  rmui::avatar(g,t,x+12,34,12,title,kind);
  x+=30;
  char line[46];
  if(pages>1)snprintf(line,sizeof line,"Page %d / %d",page,pages);
  else if(behind>0)snprintf(line,sizeof line,"%d newer",behind);
  else snprintf(line,sizeof line,"%s",sub);
  int w=lo(142,length(Tag,line));
  if(w){
    C c=(pages>1||behind>0)?gold:p.accent;
    const C bg=mix(p.bar,c,.11f);
    box(g,300-w,25,w+13,17,bg);
    rmui::label(g,306-w,29,w,Tag,line,c,bg,Right);
  }
  rmui::label(g,x,28,294-w-x,Head,title,white,p.bar);
  g.drawFastHLine(0,50,320,p.line);
  g.drawFastHLine(0,50,x+4,p.accent);
}
// The same weather and city lights as Home, at lower contrast and only
// behind the bubbles. The existing caret redraw supplies all the frames.
struct DimLights {
  Canvas& g;
  C base;
  void fillRect(int x,int y,int w,int h,C c){g.fillRect(x,y,w,h,mix(base,c,.37f));}
  void drawFastHLine(int x,int y,int w,C c){fillRect(x,y,w,1,c);}
  void drawFastVLine(int x,int y,int h,C c){fillRect(x,y,1,h,c);}
};
inline void city(Canvas&g,const Theme&t,int y,int h,uint32_t ms,bool enabled){
  rmface::wallpaper(g,t,y,h);
  if(!enabled || h<16 || !rabbitScene(t.scene))return;
  int id=t.scene-SCENE_NEONRABBIT;
  if(id<0||id>=9)return;
  DimLights d{g,t.bg};
  compactMotion(d,id,ms/500,y+3,h-6,3,66);
  compactMotion(d,id,ms/500+13,y+3,h-6,251,66);
}
inline C statusColor(int state,const Ink&p){
  // Increase text contrast on a warm tinted outgoing bubble. A single
  // check stays visually distinct from both a failure and an acknowledgement.
  return state==ST_FAILED?mix(coral,white,.24f):state==ST_WAITING?gold:state==ST_DELIVERED?mint:
         state==ST_SENT?mix(p.accent,white,.40f):fog;
}
inline void receipt(Canvas&g,int x,int y,int state,C c,C bg){
  if(state==ST_FAILED){
    g.fillCircle(x+6,y+4,6,c);g.fillRect(x+5,y,2,5,bg);g.fillRect(x+5,y+6,2,2,bg);
  }else if(state==ST_SENDING||state==ST_WAITING){
    g.drawCircle(x+6,y+4,5,c);g.drawFastVLine(x+6,y+1,4,c);g.drawFastHLine(x+6,y+4,3,c);
  }else if(state==ST_SENT||state==ST_DELIVERED){
    for(int d=0;d<(state==ST_DELIVERED?2:1);d++){
      int k=x+4*d;
      for(int j=0;j<2;j++){
        g.drawLine(k,y+4+j,k+3,y+7+j,c);
        g.drawLine(k+3,y+7+j,k+9,y+1+j,c);
      }
    }
  }
}
inline C messageFill(const Ink&p,bool out,bool mention,bool compact,bool on){
  if(on)return p.active;
  if(mention)return mix(p.card,gold,.125f);
  if(out)return mix(p.card,p.accent,.15f);
  return compact?mix(p.bg,p.card,.63f):p.card;
}
inline void bubble(Canvas&g,const Ink&p,int x,int y,int w,int h,C bg,C c,bool out,bool mention,
                   bool compact,bool selected){
  const C rim=selected?p.accent:mention?gold:mix(bg,c,out?.43f:.23f);
  if(compact){
    g.fillRect(x,y,w,h,bg);g.fillRect(x,y+2,3,h-4,selected?p.accent:c);
    if(selected)g.drawRect(x,y,w,h,rim);
    return;
  }
  panel(g,x,y,w,h,rim,bg,selected);
  const int tip=out?x+w-1:x;
  for(int i=0;i<5;i++){
    const int xx=tip+(out?i:-i);
    g.drawFastVLine(xx,y+h-11+i,6-i,rim);
    if(i<4)g.drawFastVLine(xx,y+h-10+i,4-i,bg);
  }
  if(mention)g.fillRect(x+3,y+7,2,h-16,gold);
}
inline void divider(Canvas&g,const Ink&p,int y){
  C c=mix(p.bg,gold,.49f);
  g.drawFastHLine(12,y-9,105,c);g.drawFastHLine(203,y-9,105,c);
  type(g,118,y-13,84,Tag,"NEW",gold,p.bg,Centre);
  g.fillRect(122,y-10,3,3,gold);g.fillRect(195,y-10,3,3,gold);
}
inline void smile(Canvas&g,int x,int y,C c,C base){
  g.fillCircle(x,y,9,c);g.fillCircle(x,y,7,base);
  for(int j=-1;j<2;j+=2)g.fillRect(x+3*j-1,y-3,2,2,c);
  g.drawFastHLine(x-2,y+4,5,c);g.drawPixel(x-3,y+3,c);g.drawPixel(x+3,y+3,c);
}
inline void pickerHeader(Canvas&g,const Theme&t){
  const Ink p(t);
  box(g,184,20,130,19,p.active);
  if(!keypad)rmui::plane(g,193,23,p.accent,p.active);
  type(g,keypad?184:209,25,keypad?130:103,Tag,keypad?"Q  Quick replies":"Quick replies",p.accent,p.active,Centre);
}
inline void pickerCell(Canvas&g,const Theme&t,int x,int y,bool selected,int index){
  const Ink p(t);
  panel(g,x+1,y+1,40,40,selected?p.accent:mix(p.card,p.line,.51f),selected?p.active:p.card,selected);
  drawEmojiGlyph(g,index,x+5,y+5,2);
}
} // namespace rmmsg
#endif
