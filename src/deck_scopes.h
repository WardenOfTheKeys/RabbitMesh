// The instruments and safety pages in the shared tools style: Skimmer check, Flock cameras,
// Motion, Airtime, Nearby radar, Spectrum, the MECP inbox, and the "which way" pointer. Drawing
// only: each page takes the model its tool already fills, and keeps the rows and columns its
// touch code counts on.
#pragma once
#include "deck_pages.h"
#if RM_TOOLS_UI
namespace rmtools {
inline int px(float v){return (int)lroundf(v);}

// ---- shared pieces --------------------------------------------------------------------------
// A headline: the Head letters drawn larger (half = twice the scale), smoothed from their 4-bit
// masks so the edges stay clean. The Big type has figures only.
inline int bannerWidth(const char*s,int half){return length(Head,s)*half/2;}
template<class G> inline void banner(G&g,int x,int y,int half,const char*s,C ink,C back){
  C ramp[16];
  for(int k=0;k<16;k++)ramp[k]=mix(back,ink,k/15.f);
  int at=0;                                                   // in half pixels
  for(;*s;at+=advance(Head,*s)*half,s++){
    const Glyph&a=glyph(Head,*s);
    if(*s==' '||!a.w)continue;
    const auto*d=masks()+a.off;
    auto dot=[&](int i,int j){
      if(i<0||j<0||i>=a.w||j>=a.h)return 0;
      const int k=j*a.w+i;return int(k&1?d[k>>1]&15:d[k>>1]>>4);
    };
    for(int v=0;v<(a.h+1)*half/2;v++)for(int u=0;u<(a.w+1)*half/2;u++){
      const float fx=(u+.5f)*2/half-.5f,fy=(v+.5f)*2/half-.5f;
      const int i=(int)floorf(fx),j=(int)floorf(fy);
      const float q=fx-i,w=fy-j;
      const float m=(dot(i,j)*(1-q)+dot(i+1,j)*q)*(1-w)+(dot(i,j+1)*(1-q)+dot(i+1,j+1)*q)*w;
      const int k=bound(int((m-7.5f)*1.7f+8.f),0,15);         // crisper than plain smoothing
      if(k)g.drawPixel(x+at/2+u,y+a.dy*half/2+v,ramp[k]);
    }
  }
}
// The tools write their messages in small letters; here a line starts with a capital.
struct Line {
  char s[96];
  explicit Line(const char*t){snprintf(s,sizeof s,"%s",t);if(s[0]>='a'&&s[0]<='z')s[0]-=32;}
  operator const char*() const {return s;}
};
// A round scope: a dark dish lit toward the middle, three rings, a tick each 30 degrees.
template<class G> inline void dish(G&g,const Ink&p,int cx,int cy,int R,C tint){
  const C deep=mix(p.bg,rgb565(0x05060f),.45f);
  g.fillCircle(cx,cy,R,mix(deep,p.card,.55f));
  for(int k=0;k<3;k++)g.fillCircle(cx,cy,R*(8-2*k)/10,mix(mix(deep,p.card,.55f),tint,.045f*(k+1)));
  const C ring=mix(p.line,p.bg,.35f);
  g.drawCircle(cx,cy,R/3,ring);g.drawCircle(cx,cy,2*R/3,ring);
  g.drawFastHLine(cx-R+7,cy,2*R-13,ring);g.drawFastVLine(cx,cy-R+7,2*R-13,ring);
  g.drawCircle(cx,cy,R,mix(p.line,tint,.55f));
  for(int i=0;i<12;i++){
    const float a=i*(float)M_PI/6,s=sinf(a),c=cosf(a);
    const int in=i%3?R-4:R-7;
    g.drawLine(cx+px(s*in),cy-px(c*in),cx+px(s*(R-1)),cy-px(c*(R-1)),i%3?p.line:tint);
  }
}
// The sweep: solid slices that fade out behind the leading edge.
template<class G> inline void sweep(G&g,const Ink&p,int cx,int cy,int R,float at,C c){
  const C base=mix(p.bg,p.card,.45f);
  const int r=R-8;
  for(int k=11;k>=0;k--){
    const float a=at-k*.075f,b=a-.085f;
    g.fillTriangle(cx,cy,cx+px(sinf(a)*r),cy-px(cosf(a)*r),cx+px(sinf(b)*r),cy-px(cosf(b)*r),
                   mix(base,c,.42f*(1-k/12.f)));
  }
  g.drawLine(cx,cy,cx+px(sinf(at)*r),cy-px(cosf(at)*r),mix(c,white,.35f));
}
// Signal, weak to strong, as 6 px cells; peak is a white mark (0: none).
template<class G> inline void ladder(G&g,int x,int y,int w,int h,float level,float peak,bool fresh,C off){
  const int n=w/8,lit=bound(int(level*n+.5f),0,n);
  for(int i=0;i<n;i++)g.fillRect(x+8*i,y,6,h,i<lit?(fresh?mix(turquoise,lilac,i/float(n-1)):fog):off);
  if(peak>0)g.fillRect(x+bound(int(peak*w),0,w-2),y-2,2,h+4,white);
}
// Words wrapped by their real width, whole words where they fit; the last line ends in dots when
// there's more. Returns the lines drawn.
template<class G> inline int wrap(G&g,int x,int y,int w,int f,const char*s,int most,int pitch,C ink,C bg){
  int n=0;
  char line[128];
  while(*s && n<most){
    int len=0,brk=0;
    for(;s[len] && len<(int)sizeof line-1;len++){
      memcpy(line,s,len+1);line[len+1]=0;
      if(length(f,line)>w)break;
      if(s[len]==' ')brk=len;
    }
    const bool more=s[len]!=0;
    int take=more?(brk?brk:hi(1,len)):len;
    if(!brk && more)while(take>1 && ((unsigned char)s[take]&0xC0)==0x80)take--;  // never inside a letter
    if(more && n==most-1)take=lo((int)strlen(s),(int)sizeof line-1);            // the rest: type() cuts it with dots
    memcpy(line,s,take);line[take]=0;
    nameLine(g,x,y+n*pitch,w,f,line,ink,bg);
    n++;s+=take;while(*s==' ')s++;
  }
  return n;
}
// ---- which way (direction_draw.h) -------------------------------------------------------------
// The 36 px pane under a meter: an arrow in a dial when there's a way to go, else why not yet.
template<class G> inline void pointer(G&g,const Theme&t,int x,int y,int w,C bg,bool arrow,float rel,
                                      const char*head,const char*detail,C c){
  const Ink p(t);
  const int cx=x+17,cy=y+17;
  g.fillCircle(cx,cy,16,mix(bg,c,arrow?.20f:.10f));
  g.drawCircle(cx,cy,16,mix(bg,c,arrow?.85f:.40f));
  if(arrow){
    const float s=sinf(rel),k=-cosf(rel);                       // up is the way you're walking
    auto at=[&](float along,float side,int&u,int&v){u=cx+px(s*along-k*side);v=cy+px(k*along+s*side);};
    int ax,ay,bx,by,dx,dy,ex,ey;
    at(13,0,ax,ay);at(-9,9,bx,by);at(-4,0,dx,dy);at(-9,-9,ex,ey);
    g.fillTriangle(ax,ay,bx,by,dx,dy,c);
    g.fillTriangle(ax,ay,ex,ey,dx,dy,mix(c,white,.45f));
  }else mark(g,cx-7,cy-7,Fox,mix(bg,c,.8f),bg);
  type(g,x+42,y+4,w-42,Head,head,c,bg);
  type(g,x+42,y+22,w-42,Text,detail,fog,bg);
}

// ---- Skimmer check ------------------------------------------------------------------------------
template<class G,class M> inline void skimPage(G&g,const Theme&t,const M&m){
  const Ink p(t);char a[64];
  uint8_t near=0;bool gadget=false;          // what the named modules say; the weak ones only make a gadget
  for(int i=0;i<m.n;i++){if(!m.rows[i].weak)near=hi(near,m.rows[i].close);else if(m.rows[i].close)gadget=true;}
  const bool waiting=m.listening && !near && m.secs<20;
  const bool quiet=m.listening && !near && !waiting;
  C c=blue;
  const char*head="NOTHING HEARD",*l1="No skimmer-type module heard here",*l2="Not proof it's safe: many can't be heard";
  if(!m.listening){c=gold;head="CAN'T LISTEN";l1=m.why;l2="";}
  else if(near==2){c=coral;head="CHECK THE READER";l1="A serial module right at this spot";l2="Look for loose parts, or pay inside";}
  else if(near==1){c=gold;head="CHECK AROUND";l1="A serial module nearby, not at this spot";l2="Check the other pumps or readers";}
  else if(waiting){c=turquoise;head="LISTENING";snprintf(a,sizeof a,"Hold the %s to the reader",m.dev);l1=a;l2="";}
  else if(gadget){head="LIKELY A GADGET";l1="A radio many gadgets have is near";l2="Look the reader over anyway";}
  char s[24];snprintf(s,sizeof s,"%lus",(unsigned long)m.secs);
  title(g,p,"Skimmer Check",Shield,c,m.listening?s:"OFF",m.listening?fog:gold);
  const C fill=mix(p.card,c,.13f);
  panel(g,5,46,310,72,c,fill,true);
  // the badge: a shield with the answer in it
  const C edge=mix(c,white,.25f),in=mix(fill,c,.30f);
  for(int k=0;k<2;k++){
    const int d=k*2;const C q=k?in:edge;
    g.fillRect(17+d,58+d,38-2*d,24-d,q);
    g.fillTriangle(17+d,82,54-d,82,36,105-d-d/2,q);
  }
  if(waiting)for(int i=0;i<3;i++){const int h=6+6*i;g.fillRect(26+8*i,86-h,4,h,(int)(m.secs%4)>i?edge:mix(in,edge,.35f));}
  else if(quiet)g.fillRect(28,76,17,5,edge);          // a dash, not a tick: silence proves nothing
  else{g.fillRect(34,64,5,17,edge);g.fillRect(34,85,5,5,edge);}
  banner(g,68,53,bannerWidth(head,4)<=238?4:3,head,mix(c,white,.18f),fill);
  type(g,68,82,240,Tag,l1,white,fill);
  if(waiting){g.fillRect(68,101,236,4,mix(fill,white,.12f));g.fillRect(68,101,236*(int)m.secs/20,4,c);}
  else type(g,68,99,240,Text,l2,fog,fill);
  type(g,9,125,222,Tag,"MODULES HEARD, CLOSEST FIRST",p.accent,p.bg);
  if(m.n){snprintf(s,sizeof s,"%d / %d",m.sel+1,m.n);type(g,240,125,70,Tag,s,fog,p.bg,Right);}
  else{
    box(g,5,139,310,75,p.card);
    type(g,10,157,300,Head,m.listening?"None in the last 30 s":"Not listening",white,p.card,Centre);
    type(g,10,182,300,Text,"Hears Bluetooth serial modules and ESP hotspots",fog,p.card,Centre);
  }
  const int start=bound(m.sel-2,0,hi(0,m.n-3));
  for(int j=0;j<3 && start+j<m.n;j++){
    const auto&r=m.rows[start+j];
    const bool on=start+j==m.sel;const int y=139+26*j;
    const C bg=on?p.active:p.card,rc=r.close==2?coral:r.close==1?gold:fog;
    box(g,5,y,310,24,bg);
    if(on)g.fillRect(5,y+2,3,20,p.accent);
    chip(g,14,y+4,82,r.close==2?"RIGHT HERE":r.close==1?"NEAR":"FAR",rc,bg);
    nameLine(g,104,y+7,143,Head,r.name,white,bg);
    snprintf(s,sizeof s,"%d",r.rssi);
    type(g,250,y+8,34,Tag,s,white,bg,Right);bars(g,291,y+6,r.rssi,rc,bg);
  }
  foot(g,p,m.n?(keypad?"Center for details      A find is not proof":"Press for details      A find is not proof")
              :"A find is a reason to look, not proof");
}

// ---- Flock cameras: returns where the "which way" pane goes, or -1 -------------------------------
template<class G,class M> inline int camPage(G&g,const Theme&t,const M&m){
  const Ink p(t);char a[96];
  title(g,p,"Flock Cameras",Cam,gold,m.listening?"LISTENING":"NOT LISTENING",m.listening?mint:fog);
  if(m.listening){
    if(m.wifi)snprintf(a,sizeof a,"Channel %u",m.ch);else strcpy(a,"Bluetooth only");
    type(g,9,47,95,Tag,a,p.accent,p.bg);
    snprintf(a,sizeof a,"%lu heard    %u camera-like",(unsigned long)m.heard,m.camLike);
    type(g,108,47,203,Text,a,white,p.bg,Right);
  }else type(g,9,47,302,Text,Line(m.note[0]?m.note:"Press to listen"),fog,p.bg);
  const C hot=!m.target?p.line:m.level==2?coral:m.level==1?gold:p.line;
  panel(g,5,60,310,105,hot,p.card,m.target && m.level==2);
  int slot=-1;
  if(!m.target){
    mark(g,153,88,Cam,m.listening?p.accent:fog,p.card);
    type(g,10,112,300,Head,m.listening?"Nothing heard yet":"Not listening",white,p.card,Centre);
    type(g,10,133,300,Text,m.listening?"The best match shows here":
         keypad?"Center to listen for cameras":"Press to listen for cameras",fog,p.card,Centre);
  }else{
    type(g,14,length(Head,Line(m.what))<=238?67:69,238,length(Head,Line(m.what))<=238?Head:Tag,Line(m.what),m.level==2?coral:m.level==1?gold:white,p.card);
    chip(g,260,65,46,m.ble?"BT":"WIFI",m.ble?lilac:blue,p.card);
    snprintf(a,sizeof a,"%s    %lus ago",m.mac,(unsigned long)m.agoS);
    type(g,14,84,210,Text,a,fog,p.card);
    snprintf(a,sizeof a,"%d dBm",m.dbm);type(g,230,84,76,Tag,a,white,p.card,Right);
    ladder(g,14,97,292,8,m.strength,0,m.agoS<10,p.line);
    slot=110;
    const C v=m.vLevel==2?mint:m.vLevel==1?gold:fog;
    type(g,14,151,292,m.vLevel==2 && length(Tag,m.verdict)<=292?Tag:Text,Line(m.verdict),v,p.card);
  }
  panel(g,5,169,310,46,p.line,p.card);
  mark(g,12,174,Pin,m.mapped?mint:gold,p.card);
  type(g,33,175,94,Tag,"CAMERA MAP",white,p.card);
  type(g,128,175,180,Text,"(c) OpenStreetMap, flock-you",fog,p.card,Right);
  nameLine(g,33,m.near2[0]?188:194,275,Tag,Line(m.near1),m.mapped?white:gold,p.card);
  if(m.near2[0])nameLine(g,33,202,275,Text,Line(m.near2),fog,p.card);
  foot(g,p,m.listening && m.target?(keypad?"Center: open this one":"Press: open this one"):
           m.listening?(keypad?"Center to stop listening":"Press to stop listening"):(keypad?"Center to listen":"Press to listen"));
  return slot;
}

// ---- Motion ----------------------------------------------------------------------------------------
template<class G,class M> inline void motionPage(G&g,const Theme&t,const M&m){
  const Ink p(t);char a[80];
  const bool on=m.state!=M::OFF,moving=m.state==M::MOTION,learning=m.state==M::LEARNING;
  const C c=moving?coral:m.state==M::STILL?mint:learning?gold:fog;
  title(g,p,"Motion",Signal,c,on?"WIFI SENSING":"NOT RUNNING",on?mint:fog);
  const int R=73,cx=82,cy=120;
  dish(g,p,cx,cy,R,on?c:fog);
  // One antenna knows that something moved, never where: rings go out all round, no blips.
  if(on)sweep(g,p,cx,cy,R,m.phase*(moving?3.0f:1.5f),c);
  if(on && !learning){
    const int rings=moving?3:1;
    for(int i=0;i<rings;i++){
      const float f=fmodf(m.phase/(moving?1.2f:2.5f)+i/(float)rings,1.f);
      const int r=6+int(f*(R-10));
      const C q=mix(p.card,c,(moving?.95f:.55f)*(1-f)+.05f);
      g.drawCircle(cx,cy,r,q);if(moving)g.drawCircle(cx,cy,r-1,q);
    }
  }
  if(learning){                                              // the rim fills up as it learns the room
    const int n=int(m.learned*60+.5f);
    for(int i=0;i<60;i++){
      const float q=i*(float)M_PI/30,s=sinf(q),k=cosf(q);
      const C z=i<n?gold:p.line;
      for(int w=0;w<2;w++)g.drawLine(cx+px(s*(R-9))+w,cy-px(k*(R-9)),cx+px(s*(R-3))+w,cy-px(k*(R-3)),z);
    }
  }
  static const char*WORD[]={"LEARNING","STILL","MOTION","NO SIGNAL","OFF"};
  const int f=bannerWidth(WORD[m.state],4)<=92?4:3,w=bannerWidth(WORD[m.state],f)+20;
  const C plate=mix(p.bg,c,.16f);
  panel(g,cx-w/2,cy-17,w,34,c,plate);
  banner(g,cx-w/2+10,cy-11*f/4,f,WORD[m.state],mix(c,white,.25f),plate);

  panel(g,163,46,152,55,moving?coral:p.line,p.card);
  if(learning){
    type(g,171,53,136,Tag,"LEARNING THE ROOM",gold,p.card);
    snprintf(a,sizeof a,"%lus left",(unsigned long)m.learnLeftS);
    type(g,171,67,136,Head,a,white,p.card);
    type(g,171,86,138,Text,"Keep it still, or leave",fog,p.card);
  }else{
    type(g,171,53,70,Tag,"MOVED",p.accent,p.card);
    type(g,240,53,67,Tag,"LAST",p.accent,p.card,Right);
    snprintf(a,sizeof a,"%lu",(unsigned long)m.events);number(g,171,66,64,on?a:"--",white,p.card);
    if(!on || !m.haveLast)strcpy(a,"--");
    else if(!m.lastAgoS)strcpy(a,"Now");
    else if(m.lastAgoS<100)snprintf(a,sizeof a,"%lus",(unsigned long)m.lastAgoS);
    else snprintf(a,sizeof a,"%lum",(unsigned long)(m.lastAgoS/60));
    type(g,235,66,72,Value,a,white,p.card,Right);
    type(g,171,86,138,Text,"It can't tell where",fog,p.card);
  }
  // how hard: the white mark is where movement starts
  type(g,165,106,60,Tag,"LEVEL",p.accent,p.bg);
  ladder(g,212,106,103,8,learning?m.learned:lo(200,int(m.level*100))/200.f,0,on,p.line);
  if(!learning)g.fillRect(262,103,2,14,white);
  panel(g,163,120,152,73,p.line,p.card);
  type(g,171,126,136,Tag,"LAST MINUTE",p.accent,p.card);
  const int gx=179,gy=140,gh=47;
  for(int x=gx;x<gx+120;x+=6)g.drawFastHLine(x,gy+gh/2,3,mix(p.card,white,.45f));
  for(int i=0;i<60;i++){
    const float v=m.hist[i]>2?1:m.hist[i]/2;
    const int h=int(v*gh);
    if(h<1)continue;
    const C b=m.hist[i]>=1?coral:mix(turquoise,p.card,.25f);
    g.fillRect(gx+2*i,gy+gh-h,2,h,mix(b,p.card,.35f));g.fillRect(gx+2*i,gy+gh-h,2,lo(2,h),b);
  }
  if(m.warn[0]){
    const C fill=mix(p.bg,gold,.18f);
    box(g,5,197,310,19,fill);mark(g,11,199,Alert,gold,fill);type(g,32,203,278,Tag,Line(m.warn),white,fill);
  }else{
    snprintf(a,sizeof a,"%.0f frames/s    %d dBm",m.fps,m.rssi);
    const int r=length(Text,a);
    nameLine(g,9,202,292-r,Text,m.via,white,p.bg);type(g,311-r,202,r,Text,a,fog,p.bg,Right);
  }
  foot(g,p,m.sound?"C Learn the room again      S Mute":"C Learn the room again      S Sound on");
}

// ---- Airtime ----------------------------------------------------------------------------------------
template<class G,class M> inline void airPage(G&g,const Theme&t,const M&m){
  const Ink p(t);char a[48];
  title(g,p,"Airtime",Timer,p.accent,m.radio,fog);
  const C load=m.load1>=30?coral:m.load1>=10?gold:mint;
  panel(g,5,46,118,49,load,p.card);
  type(g,13,52,104,Tag,"LOAD, 1 MIN",load,p.card);
  snprintf(a,sizeof a,m.load1<10?"%.1f":"%.0f",m.load1);
  number(g,13,67,72,a,white,p.card,Big);
  type(g,17+length(Big,a),76,24,Head,"%",fog,p.card);
  const char*names[]={"AVG 10M","PEAK","OUR TX"};
  const float v[]={m.load10,m.peak,m.txPct10};
  const C ink[]={fog,gold,lilac};
  for(int i=0;i<3;i++){
    const int x=127+63*i;
    panel(g,x,46,i==2?62:60,49,p.line,p.card);
    type(g,x+1,52,58,Tag,names[i],ink[i],p.card,Centre);
    snprintf(a,sizeof a,i==2?"%.2f%%":"%.1f%%",v[i]);
    const int f=fitting(Value,a,54);
    type(g,x+2,71,56,f,a,white,p.card,Centre);
  }
  panel(g,5,99,310,102,p.line,p.card);
  type(g,13,105,120,Tag,"LAST 10 MINUTES",p.accent,p.card);
  float top=hi(2,(int)ceilf(m.peak*1.2f));
  if(m.duty>0 && m.duty*1.2f>top)top=m.duty*1.2f;
  const int gx=10,gy=120,gh=75;
  auto row=[&](float q){return gy+gh-bound(int(q/top*gh+.5f),0,gh);};
  for(int i=0;i<3;i++)for(int x=gx;x<310;x+=5)g.drawFastHLine(x,gy+gh*i/3,2,p.line);
  if(m.a){
    const int n=m.a->BARS;
    for(int k=0;k<n;k++){
      const float rx=m.a->barPct(n-1-k,false),tx=m.a->barPct(n-1-k,true);
      const int x=gx+k*300/n,w=300/n-1,y0=row(rx),y1=row(rx+tx);
      const C h=k==n-1?white:turquoise;
      if(y0<gy+gh){g.fillRect(x,y0,w,gy+gh-y0,mix(h,p.card,.40f));g.fillRect(x,y0,w,lo(2,gy+gh-y0),h);}
      if(tx>0)g.fillRect(x,lo(y1,y0-2),w,hi(2,y0-y1),lilac);
    }
  }
  const int avg=row(m.load10);
  for(int x=gx;x<310;x+=8)g.drawFastHLine(x,avg,5,white);
  snprintf(a,sizeof a,"Scale %.0f%%    dashes: average",top);
  type(g,135,105,172,Text,a,fog,p.card,Right);
  if(m.duty>0){
    const int y=row(m.duty);
    g.drawFastHLine(gx,y,300,coral);
    snprintf(a,sizeof a,"%.0f%% duty limit",m.duty);
    const int w=length(Tag,a)+8;
    box(g,12,y+3,w,13,p.card);type(g,16,y+5,w-6,Tag,a,coral,p.card);
  }
  const float all=m.a?m.a->totalRxMs+m.a->totalTxMs:0,rx=all>0?m.a->totalRxMs/all:1;
  box(g,5,207,310,8,all>0?lilac:p.line);
  const int w=all>0?int(310*rx):0;
  if(w>6)box(g,5,207,w,8,turquoise);
  g.fillRect(9,223,8,8,turquoise);
  snprintf(a,sizeof a,"Heard %.0f%%",all>0?rx*100:0.f);type(g,21,223,72,Tag,a,white,p.bg);
  g.fillRect(96,223,8,8,lilac);
  snprintf(a,sizeof a,"Ours %.0f%%",all>0?(1-rx)*100:0.f);type(g,108,223,72,Tag,a,white,p.bg);
  // Who used it: Carrot hogs (meshtools.cpp), a tap or Center away.
  panel(g,184,219,131,20,p.accent,p.active);toolIcon(g,187,221,3,rgb565(0xff9538));
  type(g,205,225,107,Tag,keypad?"Who? Center":"Who used it?",p.accent,p.active,Centre);
}

// ---- Nearby radar: the list's rows and left edge are where RadarView::touch looks for them -------------
inline C blipInk(int type){return type==2?mint:type==3?gold:type==4?rose:blue;}
template<class G> inline void blipShape(G&g,int x,int y,int type,C c){
  if(type==2)g.fillTriangle(x,y-4,x-4,y+3,x+4,y+3,c);
  else if(type==3)g.fillRect(x-3,y-3,6,6,c);
  else if(type==4){g.fillTriangle(x-4,y,x+4,y,x,y-4,c);g.fillTriangle(x-4,y,x+4,y,x,y+4,c);}
  else g.fillCircle(x,y,3,c);
}
template<class G,class M> inline void radarPage(G&g,const Theme&t,const M&m){
  const Ink p(t);char a[48],b[32];
  title(g,p,"Nearby",Pin,mint,keypad?"LEFT / RIGHT  RANGE":"Z / X  RANGE",fog);
  const int R=94,cx=R+6,cy=deckdraw::BODY_Y+3+R;
  dish(g,p,cx,cy,R,p.accent);
  sweep(g,p,cx,cy,R,m.sweep,p.accent);
  const C ring=mix(p.bg,p.card,.45f);
  box(g,cx-6,cy-R+7,13,12,ring);type(g,cx-5,cy-R+9,11,Tag,"N",white,ring,Centre);
  for(int k=1;k<=2;k++){
    deckcore::distText(b,sizeof b,m.rangeM*k/3,m.miles);
    type(g,cx+3,cy+R*k/3-10,70,Text,b,fog,ring);
  }
  if(!m.haveMe){
    const C fill=mix(p.bg,gold,.16f);
    panel(g,cx-68,cy+14,136,33,gold,fill);
    type(g,cx-64,cy+20,128,Tag,"NO POSITION YET",gold,fill,Centre);
    type(g,cx-64,cy+33,128,Text,"GPS, or Settings",white,fill,Centre);
  }
  for(int pass=0;pass<2 && m.haveMe;pass++)for(int i=0;i<m.n;i++){      // the picked one last, on top
    if((i==m.sel)!=(pass==1))continue;
    const auto&q=m.b[i];
    double fx=q.eastM/m.rangeM,fy=q.northM/m.rangeM;
    const double r=sqrt(fx*fx+fy*fy);
    if(r>1){fx/=r;fy/=r;}
    const int x=cx+int(fx*(R-4)),y=cy-int(fy*(R-4));
    float since=fmodf(m.sweep-(float)(q.brg*M_PI/180),2*(float)M_PI);
    if(since<0)since+=2*(float)M_PI;
    const C full=blipInk(q.type),c=mix(mix(ring,full,.60f),mix(full,white,.25f),since<2.5f?1-since/2.5f:0);
    if(i==m.sel){
      for(int s=1;s<12;s++)g.fillRect(cx+(x-cx)*s/12,cy+(y-cy)*s/12,1,1,white);
      g.drawCircle(x,y,8,white);g.drawCircle(x,y,7,mix(ring,white,.45f));
    }
    if(r>1){g.drawCircle(x,y,3,c);g.drawCircle(x,y,2,c);}
    else blipShape(g,x,y,q.type,c);
  }
  g.fillCircle(cx,cy,4,p.accent);g.fillCircle(cx,cy,2,white);
  const int lx=2*R+14,lw=320-lx-4,top=deckdraw::BODY_Y+16;
  snprintf(a,sizeof a,"%d NEAR",m.n);
  type(g,lx+2,46,60,Tag,a,p.accent,p.bg);
  deckcore::distText(b,sizeof b,m.rangeM,m.miles);
  type(g,lx+66,46,lw-68,Tag,b,white,p.bg,Right);
  const int rows=(240-deckdraw::BODY_Y-24)/22;
  for(int k=0;k<rows && m.first+k<m.n;k++){
    const int i=m.first+k,y=top+22*k;
    const auto&q=m.b[i];const bool on=i==m.sel;const C bg=on?p.active:p.card;
    box(g,lx,y,lw,21,bg);
    if(on)g.fillRect(lx,y+2,2,17,p.accent);
    blipShape(g,lx+8,y+10,q.type,blipInk(q.type));
    nameLine(g,lx+15,y+2,lw-18,Tag,q.name,white,bg);
    deckcore::distText(b,sizeof b,q.dist,m.miles);
    type(g,lx+15,y+12,50,Text,b,fog,bg);
    snprintf(a,sizeof a,"%d %s",(int)lround(q.brg),deckcore::compass(q.brg));
    type(g,lx+63,y+12,lw-66,Text,a,fog,bg,Right);
  }
  if(!m.n){
    box(g,lx,top,lw,60,p.card);
    type(g,lx+6,top+12,lw-12,Tag,"NOBODY YET",white,p.card,Centre);
    type(g,lx+4,top+29,lw-8,Text,"Contacts with a",fog,p.card,Centre);
    type(g,lx+4,top+42,lw-8,Text,"position go here",fog,p.card,Centre);
  }
}

// ---- Spectrum: the trace's left edge (26) and width (290) are the touch cursor's -------------------------
inline C heatInk(const Ink&p,float h){
  const C s[]={mix(p.bg,rgb565(0x05060f),.5f),rgb565(0x2a2f86),rgb565(0x8a3cc8),rose,gold,white};
  if(h<=0)return s[0];
  if(h>=1)return s[5];
  const int k=int(h*5);
  return mix(s[k],s[k+1],h*5-k);
}
template<class G,class M> inline void spectrumPage(G&g,const Theme&t,const M&m){
  using namespace speccore;
  const Ink p(t);char a[56];const auto&s=*m.s;
  title(g,p,"Spectrum",Radio,mint,m.owns?"MESH PAUSED":m.frozen?"HELD, MESH ON":keypad?"UNAVAILABLE":"RADIO BUSY",m.owns?coral:m.frozen?mint:gold);
  if(m.span.start<=0){                                        // it never got the radio: nothing to plot
    panel(g,5,46,310,100,p.line,p.card);
    mark(g,153,63,Radio,gold,p.card);
    type(g,10,88,300,Head,keypad?"Not on this device":"The radio is busy",white,p.card,Centre);
    type(g,10,110,300,Text,keypad?"The sweep needs the T-Deck's radio":"Stop the wardrive or range test, then reopen",fog,p.card,Centre);
    return;
  }
  const int pk=s.strongestBin();
  snprintf(a,sizeof a,"%.0f MHz   Floor %d",m.spanMHz,s.floorDbm);
  type(g,8,47,124,Text,a,fog,p.bg);
  snprintf(a,sizeof a,"PEAK  %.3f   %d dBm",m.span.freq(pk),s.rssi[pk]);
  type(g,134,47,178,Tag,a,gold,p.bg,Right);
  const int gx=26,gw=290,ty=62,th=78;
  const C back=mix(p.bg,p.card,.55f);
  g.fillRect(gx,ty,gw,th,back);
  int low=s.floorDbm-6,high=s.floorDbm+40;
  for(int i=0;i<BINS;i++)high=hi(high,s.peak[i]+4);
  high=lo(high,-5);
  auto row=[&](int v){return bound(ty+th-1-int((long)(v-low)*(th-1)/(high-low)),ty,ty+th-1);};
  for(int k=0;k<=2;k++){
    const int v=low+(high-low)*k/2,y=row(v);
    for(int x=gx;x<gx+gw;x+=5)g.drawFastHLine(x,y,2,p.line);
    snprintf(a,sizeof a,"%d",v);type(g,-5,bound(y-4,ty,ty+th-9),29,Text,a,fog,p.bg,Right);
  }
  int lx=-1,ly=0;
  for(int x=0;x<gw;x++){
    const int v=colMax(s.rssi,x,gw),y=row(v);
    const int q=bound((v-s.floorDbm)*4,0,200);
    const C c=q<100?mix(turquoise,lilac,q/100.f):mix(lilac,rose,(q-100)/100.f);
    const int all=ty+th-y;
    for(int k=0;k<4;k++){                                     // the fill fades toward the floor
      const int y0=y+all*k/4,y1=y+all*(k+1)/4;
      if(y1>y0)g.drawFastVLine(gx+x,y0,y1-y0,mix(back,c,.46f-.11f*k));
    }
    g.drawPixel(gx+x,row(colMax(s.peak,x,gw)),lilac);
    if(lx>=0)g.drawLine(lx,ly,gx+x,y,c);
    lx=gx+x;ly=y;
  }
  if(m.meshMHz>=m.span.start && m.meshMHz<=m.span.stop()){
    const int x=gx+int((m.meshMHz-m.span.start)/(m.span.stop()-m.span.start)*(gw-1));
    for(int y=ty;y<ty+th;y+=4)g.drawFastVLine(x,y,2,gold);
    const int tx=x+36>gx+gw?x-34:x+3;
    type(g,tx,ty+2,32,Tag,"MESH",gold,back);
  }
  if(!m.frozen && m.owns)g.drawFastVLine(gx+s.pos*gw/BINS,ty,th,mix(back,white,.40f));
  const int cx=gx+m.cursor*gw/BINS+gw/BINS/2;
  g.drawFastVLine(cx,ty,th,white);
  snprintf(a,sizeof a,"%.3f MHz   %d dBm",m.span.freq(m.cursor),s.rssi[m.cursor]);
  const int w=length(Tag,a)+14,bx=cx+5+w>316?cx-5-w:cx+5;
  panel(g,bx,ty+14,w,17,white,p.bg);type(g,bx+7,ty+18,w-12,Tag,a,white,p.bg);
  const int wy=ty+th+3;                                       // the waterfall, newest on top
  for(int r=0;r<WF_ROWS;r++)for(int x=0;x<gw;){
    auto cell=[&](int at){
      int v=-200;
      for(int i=at*BINS/gw;i<(at+2)*BINS/gw && i<BINS;i++)v=hi(v,s.wfAt(r,i));
      return v<=-200?heatInk(p,0):heatInk(p,heat(v,s.floorDbm));
    };
    const C c=cell(x);int e=x+2;
    while(e<gw && cell(e)==c)e+=2;
    g.fillRect(gx+x,wy+2*r,e-x,2,c);x=e;
  }
  g.drawFastVLine(cx,wy,2*WF_ROWS,mix(p.bg,white,.55f));
  const int hy=wy+2*WF_ROWS;
  for(int i=0;i<2*WF_ROWS-2;i++)g.fillRect(15,wy+1+i,6,1,heatInk(p,1-i/float(2*WF_ROWS-3)));   // the heat scale
  const float at[]={m.span.start,(m.span.start+m.span.stop())/2,m.span.stop()};
  for(int i=0;i<3;i++){snprintf(a,sizeof a,"%.2f",at[i]);type(g,gx,hy+4,gw,Text,a,fog,p.bg,Align(i));}
}

// ---- MECP inbox: 48 px cards every 52, as InboxView::touch counts them -------------------------------------
template<class G,class M> inline void mecpPage(G&g,const Theme&t,const M&m){
  const Ink p(t);char a[32];
  const C ink[]={coral,gold,mint};
  if(m.n)snprintf(a,sizeof a,"%d / %d",m.sel+1,m.n);else strcpy(a,"EMPTY");
  title(g,p,"MECP Inbox",Alert,m.n && m.items[0].sev==0?coral:gold,a,fog);
  if(!m.n){
    panel(g,5,46,310,100,p.line,p.card);
    mark(g,153,63,Alert,gold,p.card);
    type(g,10,88,300,Head,"No MECP messages yet",white,p.card,Centre);
    type(g,10,110,300,Text,"They show here, decoded, as they arrive",fog,p.card,Centre);
  }
  for(int k=0;k<3 && m.first+k<m.n;k++){
    const auto&q=m.items[m.first+k];const bool on=m.first+k==m.sel;
    const int y=deckdraw::BODY_Y+3+52*k;
    const C c=q.sev>=0 && q.sev<3?ink[q.sev]:fog,bg=mix(p.card,c,on?.17f:.05f);
    panel(g,5,y,310,48,on?c:p.line,bg,on);
    g.fillRect(8,y+5,3,38,c);
    const char*name=q.sev>=0 && q.sev<mecpcore::NSEV?mecpcore::SEV[q.sev]:"MECP";
    const int w=length(Tag,name)+12;
    box(g,16,y+3,w,13,c);type(g,18,y+6,w-4,Tag,name,rgb565(0x0b0a18),c,Centre);
    const int age=length(Tag,q.age);
    type(g,307-age,y+6,age,Tag,q.age,fog,bg,Right);
    if(q.hasPos)mark(g,286-age,y+2,Pin,c,bg);
    nameLine(g,23+w,y+6,(q.hasPos?278:299)-age-23-w,Tag,q.from,white,bg);
    const char*s=strchr(q.words,':');                          // the severity is on the tag already
    s=s?s+1:q.words;
    while(*s==' ')s++;
    const bool tall=length(Text,s)>540;                       // a third line, closer together
    wrap(g,16,tall?y+18:y+21,290,Text,s,tall?3:2,tall?9:12,q.sev<=1?white:fog,bg);
  }
  const bool pos=m.n && m.sel<m.n && m.items[m.sel].hasPos;
  if(!m.n)foot(g,p,keypad?"Center to write one":"Press to write one");
  else if(pos)foot(g,p,keypad?"Center to see it on the map      W Write":"Press to see it on the map      W Write");
  else foot(g,p,"W Write a message");
}
} // namespace rmtools
#endif
