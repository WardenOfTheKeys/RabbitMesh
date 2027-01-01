// Dry-run display tests. Sample callsigns and conversations only.
#include <cassert>
#include <string>
#include <vector>
#include <cstring>
#include <cstdio>
#include <functional>
#include <set>
#include "Arduino.h"
#include "themes.h"
#include "touch.h"
#include "rabbitmesh_ui.h"
#include "rabbitmesh_face_draw.h"
#include "emoji_data.h"
#include "letters.h"
using Canvas=LGFX;
class String:public std::string {
public:
  using std::string::string;
  String(const std::string&s):std::string(s){}
  void remove(int p,int n=-1){erase(p,n);}
  String substring(int a,int b=-1)const{return substr(a,b<0?npos:b-a);}
  operator const char*()const{return c_str();}
};
#include "view.inc"
static int scaleFont(int f){return f==0?10:f==24?24:f==18?18:f==4?22:14;}
int lgfx::LovyanGFX::textWidth(const char*s){
  int w=0;while(*s)w+=(rmtools::advance(rmtools::Head,*s++)*scaleFont(font)+7)/14;
  return w;
}
int lgfx::LovyanGFX::drawString(const char*s,int x,int y){
  int orig=x;
  for(;*s;s++){
    const auto&ch=rmtools::glyph(rmtools::Head,*s);
    int k=scaleFont(font);
    int top=y+(fontHeight()-11*k/14)/2+ch.dy*k/14;
    int w=(ch.w*k+7)/14,h=(ch.h*k+7)/14;
    auto bits=rmtools::masks()+ch.off;
    for(int v=0;v<h;v++)for(int a=0;a<w;a++){
      int addr=v*ch.h/h*ch.w+a*ch.w/w;
      int alpha=addr&1?bits[addr/2]&15:bits[addr/2]>>4;
      if(alpha)drawPixel(x+a,top+v,rmtools::mix(readPixel(x+a,top+v),fg,alpha/15.f));
    }
    x+=(rmtools::advance(rmtools::Head,*s)*k+7)/14;
  }
  return x-orig;
}
static Canvas g;
static char g_screenTitle[80];
static uint32_t nowMs=1800;
static int sends=0,picks=0,actions=0;
uint32_t millis(){return nowMs;}
struct Nav{
  Theme t;
  Theme&theme(){return t;}
  Canvas&canvas(){return g;}
  void pop(){}
  void push(View*v){delete v;}
  void toast(const char*s){toasted=s;}
  std::string toasted;
}nav;
namespace app{
  uint32_t now(){return 3600;}
  bool timeValid(){return true;}
  bool animationsOk(){return true;}
  bool screenChangesAnimate(){return true;}
  void roomLogin(void*){}
  void openOutbox(){}
}
namespace fx{void ping(int,int){}void check(int,int){}void fail(){}}
namespace outbox{int q=0;int count(){return q;}}
namespace regions{const char*effective(const uint8_t*){return "";}}
void openChannelRegionScope(const uint8_t*){}
const char*clockText(uint32_t stamp,bool){
  return stamp==1?"09:36":stamp==2?"09:38":"09:41";
}
uint16_t nameInk(const char*,uint16_t){return rmtools::lilac;}
void drawAvatar(Canvas& c,int x,int y,int r,const char*s,uint8_t k){rmui::avatar(c,nav.t,x,y,r,s,k);}
enum {NM_MUTED=1,NM_SILENT=2,ADV_TYPE_ROOM=3,OUT_PATH_UNKNOWN=255};
uint8_t notifyMode(const ConvKey&k){return k.id[1];}
struct ChannelDetails{char name[40]="Harbor Crew";struct{uint8_t secret[16];}channel;};
struct ContactInfo{
  char name[32]="Scout";
  uint8_t type=1,out_path_len=0;
  uint32_t lastmod=3480;
  struct{uint8_t pub_key[32];}id;
};
struct Node{
  ContactInfo scout;
  ContactInfo* contactByPrefix(const uint8_t*,int){return &scout;}
  int findChannelBySecret(const uint8_t*){return 0;}
  bool getChannel(int,ChannelDetails&){return true;}
  int contactsGen(){return 0;}
  uint8_t loginState(const void*){return 0;}
  const char*name(){return "Echo";}
} node,*g_node=&node;
struct History{
  uint32_t gen=0;
  int fresh=0;
  std::vector<HistMsg> records;
  HistMsg* find(uint32_t id){return id && id<=records.size()?&records[id-1]:nullptr;}
  HistMsg* last(const ConvKey&){return records.empty()?nullptr:&records.back();}
  int unread(const ConvKey&){return fresh;}
  int readMark(const ConvKey&){return records.size()-fresh;}
  void markRead(const ConvKey&){fresh=0;}
  int collect(const ConvKey&,uint32_t*ptr,int n){
    int k=min((int)records.size(),n);for(int i=0;i<k;i++)ptr[i]=i+1;return k;
  }
  Route*route(const HistMsg&){return nullptr;}
}history;
struct {uint8_t chatText=0;bool compactChat=false,showHops=true,showSnr=false,hideHashBytes=true;}ui_settings;
#include "rich.inc"
static int commits=0,confirmations=0;
void PromptView::commit(){commits++;}
void ConfirmView::press(){confirmations+=_sel?1:-1;}
#include "forms.inc"
#include "threads.inc"
static void openMessageActions(ThreadView*,uint32_t){actions++;}
static void openQuickReplies(ThreadView*){picks++;}
static void openEmojiPicker(ThreadView*){picks++;}
static std::function<void(const String&)> pickInto;
void pickEmoji(std::function<void(const String&)> done){picks++;pickInto=done;}
void ChatListView::newChatMenu(){picks++;}

static void prepare(int theme,int unread){
  using namespace rmtools;
  auto&t=nav.t;
  t.apply(g,THEMES[6+theme].palette,THEMES[6+theme].style);
  t.scene=THEMES[6+theme].scene;
  g.clearClipRect();
  std::fill(g.px.begin(),g.px.end(),t.bg);g.setFont(&fonts::Font2);
  g.fillRect(0,0,320,17,t.panel);g.drawFastHLine(0,17,320,t.line);
  int a,b;
  rmui::Bar bar={"RabbitMesh","09:41","87%",(uint16_t)unread,false,false,false,true,true,true,false,false,true,true};
  rmui::status(g,t,bar,231,a,b);
  bars(g,234,3,-48,t.green,t.panel);
  type(g,255,5,32,Tag,"87%",t.txt,t.panel,Right);
  g.drawRect(291,4,21,10,t.txt);g.fillRect(312,7,2,4,t.txt);g.fillRect(293,6,15,6,mint);
}
static void save(const std::string&name){
  if(name.empty())return;
  FILE* f=fopen((name+".ppm").c_str(),"wb");assert(f);
  fprintf(f,"P6\n320 240\n255\n");
  for(uint16_t c:g.px){
    const uint8_t p[]={(uint8_t)((c>>11)*255/31),(uint8_t)(((c>>5)&63)*255/63),(uint8_t)((c&31)*255/31)};
    assert(fwrite(p,1,3,f)==3);
  }
  assert(fclose(f)==0);
}
static int scene=0;
static void show(View&v,const std::string&name="",int unread=0){
  prepare(scene,unread);
  std::vector<uint16_t> old(g.px.begin(),g.px.begin()+320*18);
  v.draw(g);
  assert(g.cx0==0&&g.cx1==320&&g.cy0==0&&g.cy1==240);
  assert(std::equal(old.begin(),old.end(),g.px.begin()));
  save(name.empty()?"":name+"-"+std::to_string(scene));
}
static void add(const char*sender,const char*text,int state=ST_RECV,bool mention=false){
  HistMsg m{};m.id=history.records.size()+1;m.ts=m.id;
  m.flags=state==ST_RECV?(mention?HF_MENTION:0):HF_OUT;m.status=state;
  m.snr4=11;m.hops=m.id==2?1:0;
  strlcpy(m.text,text,sizeof m.text);strlcpy(m.sender,sender,sizeof m.sender);
  history.records.push_back(m);history.gen++;
}
static void list(ChatListView&v){
  auto set=[&](int i,const char*name,int k,const char*body,int ago,int unread,bool mention){
    auto&r=v._e[i];r={};r.kind=k;strlcpy(r.name,name,sizeof r.name);
    strlcpy(r.preview,body,sizeof r.preview);r.lastTs=3600-ago;r.unread=unread;r.mention=mention;
  };
  v._count=3;
  set(0,"Harbor Crew",10,"Scout: We made it to the pier.",0,3,false);
  set(1,"Scout",1,"Meet by the yellow boat?",240,1,true);
  set(2,"Relay North",2,"Battery check looks good.",1080,0,false);
  v._e[2].key.id[1]=NM_MUTED;
}
static ConvKey id(bool channel=false){
  ConvKey k;k.type=channel?CONV_CHANNEL:CONV_CONTACT;return k;
}
static void conversation(){
  history.records.clear();history.fresh=0;
  add("Scout","Meet by the yellow boat?");
  add("Echo","On my way. Five minutes.",ST_DELIVERED);
  add("Scout","See you at the pier! 👋");
  history.fresh=1;
}
static void capture(){
  ChatListView inbox;list(inbox);show(inbox,"inbox",4);
  outbox::q=2;show(inbox,"outbox",4);outbox::q=0;
  inbox._filter=String("Scout");inbox._e[0]=inbox._e[1];inbox._count=1;show(inbox,"search",4);
  inbox._count=0;inbox._filter=String("Skylark");show(inbox,"nomatch",4);
  conversation();ThreadView thread(id());show(thread,"thread");
  thread.setCompose("I'll bring the radio.");show(thread,"compose");
  thread.setCompose("");
  EmojiPickerView picker(&thread);show(picker,"emoji");
  history.records.clear();
  add("Jetty","The tide is turning.");
  add("Echo","Line two is clear.",ST_SENT);history.records[1].repeats=3;
  add("Scout","@Echo can you hear us?",ST_RECV,true);
  ThreadView channel(id(true));show(channel,"channel");
  ui_settings.compactChat=true;show(channel,"compact");ui_settings.compactChat=false;
  history.records.clear();ThreadView empty(id());show(empty,"empty");
  add("Echo","Checking in.",ST_SENT);
  add("Echo","Standing by.",ST_WAITING);
  add("Echo","Back at the dock.",ST_FAILED);history.records.back().attempts=2;
  ThreadView delayed(id());show(delayed,"states");
  delayed.rotate(-1);show(delayed,"selected");
}
static void event(View&v,TouchEvent::Type type,int x,int y,int dy=0){
  TouchEvent e{};e.type=type;e.x=e.x0=x;e.y=e.y0=y;e.dy=dy;
  v.touch(e);
}
static void checks(){
  history.records.clear();history.fresh=0;
  add("Scout","OK");ThreadView d(id());show(d);
  d.setCompose("A");d.insertAtCursor("👋");d.key('Z');
  assert(d.moveCursor(-1,false));assert(d.backspace());assert(d.compose()=="AZ");
  d.insertAtCursor("👍");show(d);assert(d.compose()=="A👍Z");
  d.setCompose("This is a long draft with a symbol 📡 and another 👋 and more text all the way to the right.");
  for(int k=0;k<90;k++){d.moveCursor(-1,false);show(d);}
  assert(d._winStart==0);assert(!sends);
  d.setCompose("");show(d);
  if(rmtools::keypad){
    d.press();assert(picks==1);d.rotate(-1);d.press();assert(actions==1);
  }else{
    event(d,TouchEvent::Tap,180,220);assert(picks==1);
    event(d,TouchEvent::Tap,100,d._hitTop[0]+6);assert(actions==1);
    ChatListView listv;list(listv);
    event(listv,TouchEvent::Tap,120,232);assert(picks==1);
  }
  d.backspace();EmojiPickerView picker(&d);picker.roll(2,1);show(picker);
  if(rmtools::keypad)picker.press();else event(picker,TouchEvent::Tap,113,107);
  assert(d.compose().length()>0 && sends==0);
  std::set<std::vector<uint16_t>> receipt;
  for(uint8_t state=ST_SENDING;state<=ST_WAITING;state++){
    history.records[0].status=state;history.records[0].flags=HF_OUT;show(d);receipt.insert(g.px);
  }
  assert(receipt.size()==5);
  history.records.clear();
  add("Long sender on a channel","WWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWW");
  for(int size=0;size<3;size++)for(int compact=0;compact<2;compact++){
    ui_settings.chatText=size;ui_settings.compactChat=compact;ui_settings.showSnr=true;
    ThreadView v(id(true));show(v);
    int h=v.heightOf(0);
    assert(h>=144);
    if(rmtools::keypad){
      assert(v._lastPage>0);int pages=v._lastPage;
      for(int a=1;a<=pages;a++){v.rotate(1);show(v);assert(v._page==a);}
      assert(v._hitBot[0]<=composeTop());
      for(int a=pages-1;a>=0;a--){v.rotate(-1);show(v);assert(v._page==a);}
    }else{
      event(v,TouchEvent::Drag,100,100,1000);show(v);
      assert(v._px>=h-158);
      event(v,TouchEvent::Drag,100,100,-1000);show(v);assert(v._px==0);
    }
    char safe[200];sanitize("A👋\n\nB👍🌙",safe,sizeof safe);g.setFont(chatFont());
    rmmsg::Lines lines(g,safe,19);
    for(int i=0;i<lines.n;i++){
      int j=lines.start[i],end=j+lines.bytes[i];while(j<end)j+=rmmsg::stride(safe+j);
      assert(j==end);
    }
  }
  ui_settings={};assert(!sends);
}

static void details(){
  const auto& t=nav.t;
  prepare(scene,0);
  std::set<std::vector<uint16_t>> moving,still;
  for(int i=0;i<16;i++){
    rmmsg::city(g,t,51,153,i*500,true);moving.insert(g.px);
    rmmsg::city(g,t,51,153,i*500,false);still.insert(g.px);
  }
  assert(moving.size()>1 && still.size()==1);
  printf("Scene %d chat wallpaper   %d active, %d still over 16 samples\n",scene+1,(int)moving.size(),(int)still.size());
  auto image=[](const char*name){save(std::string(name)+"-"+std::to_string(scene));};
  const char* shortcuts[]={"On my way.","Made it safely.","Meet me at the pier.","All clear.","Standing by.","share my position"};
  auto choices=[&](const char*title,const char*const* labels,int n){
    prepare(scene,0);drawHeader(g,title,"");
    if(!strcmp(title,"New message"))rmui::postmark(g,t);
    for(int i=0;i<n;i++)rmui::menuRow(g,t,42+i*28,28,rmui::Action,labels[i],"",i==0,false,false,title);
  };
  choices("Quick reply",shortcuts,6);image("quick");
  const char* actions[]={"reply with @mention","message Scout privately","quote into reply","older messages on the sd card"};
  choices("Message",actions,4);image("actions");
  const char* contact[]={"message a contact","join a #hashtag channel","add private channel (key)"};
  choices("New message",contact,3);image("new");
  prepare(scene,0);drawHeader(g,"Wi-Fi networks",rmtools::keypad?"R   Refresh":"Tap title to refresh");
  rmui::connection(g,t,42,28,true,"Harbor Office","saved -47 dBm");
  rmui::connection(g,t,70,28,false,"Marina Guest","open -65 dBm");
  rmui::connection(g,t,98,28,false,"Lightship","-74 dBm");image("connection");
  prepare(scene,0);drawHeader(g,"Outbox");
  rmui::menuRow(g,t,42,28,rmui::Submenu,"Scout: See you there.","sending",true,false,false,"Outbox");
  rmui::menuRow(g,t,70,28,rmui::Submenu,"Harbor Crew: On the way.","waiting",false,false,false,"Outbox");
  rmui::menuRow(g,t,98,28,rmui::Section,"how it works","",false);
  rmui::menuRow(g,t,126,28,rmui::Info,"direct","goes when they or a repeater is heard",false,false,false,"Outbox");
  rmui::menuRow(g,t,154,28,rmui::Info,"channel","goes when a repeater is heard",false,false,false,"Outbox");
  rmui::menuRow(g,t,182,28,rmui::Info,"gives up","after 12 hours or 5 rounds",false,false,false,"Outbox");image("queued");
  prepare(scene,0);drawHeader(g,"Contacts","1/38  type to find");
  rmui::filters(g,t,45,"Favourites","Distance",0);
  rmui::contact(g,t,70,34,false,"Harbor Scout with a very long name",1,"direct    0.4 mi","2m",true);
  image("filter");
  prepare(scene,0);drawHeader(g,"Contacts","0/0  type to find");
  rmui::filters(g,t,45,"All","Recent",-1);
  rmui::noResults(g,t,90,"No contacts yet","Contacts appear as adverts arrive");
  image("people-empty");
  PromptView field("Profile name","Name shown to other people","Harbor Scout",32,nullptr);
  show(field,"name");
  // A text box that takes emoji: picked, drawn, and each taken out again with one backspace.
  { PromptView e("Write","Public Meshtastic channel","",120,nullptr,false,true);
    for(char c:std::string("Carrots at noon "))e.key(c);
    const int p1=picks;e.emojis();assert(picks==p1+1);pickInto("🥕");pickInto("🐇");show(e,"write");
    assert(e._buf=="Carrots at noon 🥕🐇");assert(e.backspace());assert(e._buf=="Carrots at noon 🥕");
    pickInto("🏳️‍🌈");assert(e.backspace());assert(e._buf=="Carrots at noon 🥕");assert(e.backspace());assert(e._buf=="Carrots at noon ");picks=p1; }
  // Every emoji in the picker reaches the draft as a real one: drawn as a picture, sent as itself, gone with one backspace.
  { ThreadView d(ConvKey{});EmojiPickerView pick(&d);assert((int)pick._order.size()==emojiCount());
    for(int i=0;i<(int)pick._order.size();i++){d.setCompose("ab");pick._f=i;pick.press();const String t=d.compose();assert(t.length()>=5);
      char b[40];sanitize(t.c_str(),b,sizeof b);assert(strlen(b)==4&&isMarker(b[2])&&markerGlyph(b+2)==pick._order[i]);
      assert(d.backspace()&&d.compose()=="ab"); } }
  PromptView password("Password","Enter the password for this room","abcdefghij",24,nullptr,true);
  show(password,"secret");
  if(rmtools::keypad)password.rotate(1);else event(password,TouchEvent::Tap,285,90);
  assert(password._show);
  if(rmtools::keypad)password.rotate(-1);else event(password,TouchEvent::Tap,285,90);
  assert(!password._show);
  ConfirmView q("Clear this conversation?","Remove the saved messages on this device? Other people keep their copies.",nullptr);
  show(q,"confirm");
  int by=q._by;assert(by+26<=240);
  int beforeConfirm=confirmations;
  event(q,TouchEvent::Tap,168,by+13);assert(beforeConfirm==confirmations);
  event(q,TouchEvent::Tap,60,by+13);assert(beforeConfirm-1==confirmations);
  event(q,TouchEvent::Tap,245,by+13);assert(beforeConfirm==confirmations);
  prepare(scene,0);
  std::string longText(350,'W');
  const auto before=g.px;
  by=rmui::question(g,t,"A long confirmation on the small display",longText.c_str(),true);
  assert(by+26<=240&&std::equal(before.begin(),before.begin()+18*320,g.px.begin()));
  prepare(scene,0);drawHeader(g,"Profile name");
  rmui::field(g,t,"Long edit test with width, controls and a counter visible together",longText.c_str(),350,350,false,false,true);
  prepare(scene,1);rmui::homeTop(g,t,"09:41","Sun Dec 27",38,true,true,1500);
  rmui::recent(g,t,65,34,true,"Scout",1,"The tide is turning.","now",1,false);
  rmui::recent(g,t,99,34,false,"Harbor Crew",10,"Jetty: We made it to the pier.","4m",0,false);
  rmui::recent(g,t,133,34,false,"Relay North",2,"Battery check looks good.","18m",0,false);
  rmui::dock(g,t,-1,1);
  rmui::notice(g,t,20,"Scout",true,true);
  const rmtools::Ink p(t);
  rmtools::type(g,49,45,238,rmtools::Text,"The tide is turning.",rmtools::white,p.card);image("notification");
  prepare(scene,0);
  for(int i=0;i<3;i++)rmui::mapKeys(g,t,278,48+i*42,36,i);
  for(int i=0;i<256;i++){
    int a=0,b=0;
    rmui::Bar bar={"Harbor Scout with a very long alias","12:59 PM","100%",124,
         bool(i&1),bool(i&2),bool(i&4),bool(i&8),bool(i&16),true,bool(i&32),true,bool(i&64),bool(i&128)};
    rmui::status(g,t,bar,209,a,b);
    assert(a>rmtools::length(rmtools::Tag,bar.clock)+6 && b<=209 && b>a);
  }
}
static void reel(){
  scene=0;nowMs=1800;history.records.clear();history.fresh=0;
  ChatListView chats;list(chats);chats._focus=1;
  add("Scout","Meet by the yellow boat?");
  ThreadView d(id());
  const std::string answer="On my way. Five minutes.";
  for(int i=0;i<120;++i){
    nowMs=1800+i*1000/12;
    auto frame="clip"+std::to_string(1000+i);
    if(i<18){show(chats,frame,4);continue;}
    if(i>=27&&i<27+(int)answer.size())d.key(answer[i-27]);
    if(i==60){d.setCompose("");add("Echo",answer.c_str(),ST_SENDING);}
    if(i==68||i==76){history.records[1].status=i==68?ST_SENT:ST_DELIVERED;history.gen++;}
    if(i==88)add("Scout","See you at the pier! 👋");
    d.tick();show(d,frame);
  }
  assert(sends==0);
}

// Center on the M9 is the Enter key: it arrives as '\n', never as a press.
static void centerKey(){
#if INW_M9
  const int p0=picks,a0=actions,s0=sends;
  history.records.clear();history.fresh=0;
  { ThreadView d(id());
    d.key('\n');assert(picks==p0+1 && sends==s0);                 // empty: the emoji picker
    d.rotate(1);assert(picks==p0+2);                             // Down opens it too, in a new chat as well
    d.key('h');d.rotate(1);assert(picks==p0+3 && d.compose()=="h");   // and with words typed
    d.key('\n');assert(sends==s0+1 && picks==p0+3); }            // words: sent
  add("Scout","one");add("Scout","two");
  { ThreadView d(id());d.setCompose("draft");
    d.rotate(-1);assert(d._sel==1);
    d.key('\n');assert(actions==a0+1 && sends==s0+1 && d.compose()=="draft");   // a message picked: its actions
    d.rotate(1);assert(d._sel==-1);
    d.rotate(1);assert(picks==p0+3);                             // one Down too many doesn't open it
    const uint32_t t=nowMs;nowMs+=1000;d.rotate(1);nowMs=t;assert(picks==p0+4); }
  sends=s0;
#endif
}

int main(){
  static_assert(RM_SYSTEM_UI,"Handheld required");
  std::set<std::vector<uint16_t>> frames;
  for(scene=0;scene<9;scene++){capture();frames.insert(g.px);details();}
  assert(frames.size()==9);scene=0;checks();centerKey();
  if(getenv("RM_CHAT_MOVIE"))reel();
  printf("%s   9 themes, 12 message screens, 11 shared UI examples, busy status bars, five outgoing states, emoji, draft caret, long messages and both densities at three sizes passed.\n",rmtools::keypad?"M9":"T-Deck");
}
