// RabbitMesh: who an emergency message goes to (see sendto.h).
#include "sendto.h"
#include <Preferences.h>
#include "app.h"
#include "node.h"
#include "ui.h"

namespace sendto {

const uint8_t* Person::get() {
  if (!_loaded) {
    _loaded = true;
    Preferences p;
    if (p.begin(_ns, true)) { _set = p.getBytes(_key, _pub, sizeof _pub) == sizeof _pub; p.end(); }
  }
  return _set ? _pub : nullptr;
}
bool Person::known() { const uint8_t* pub = get(); return pub && g_node && g_node->contact(pub); }
String Person::name() {
  const uint8_t* pub = get();
  ContactInfo* c = pub && g_node ? g_node->contact(pub) : nullptr;
  if (!c) return String("not in contacts");
  char nm[40];
  sanitize(c->name, nm, sizeof nm);
  return String(nm[0] ? nm : "(no name)");
}
void Person::set(const uint8_t* pub) {
  _loaded = true;
  _set = pub != nullptr;
  if (pub) memcpy(_pub, pub, sizeof _pub);
  Preferences p;
  if (!p.begin(_ns, false)) return;
  if (pub) p.putBytes(_key, _pub, sizeof _pub);
  else if (p.isKey(_key)) p.remove(_key);
  p.end();
}

String channelName(int idx) {
  ChannelDetails ch;
  if (idx < 0 || !g_node || !g_node->getChannel(idx, ch)) return String("none joined");
  char nm[40];
  sanitize(ch.name, nm, sizeof nm);
  return String(nm);
}

void choose(std::function<void(int)> onChannel, std::function<void(const uint8_t*)> onPerson) {
  auto* m = new MenuView("Send to");
  m->action("a person...", [onPerson] {
    app::pickContact("Send to", [onPerson](const uint8_t* pub) { onPerson(pub); nav.pop(); });   // and this list
  });
  m->header("channels");
  for (int i = 0; g_node && i < MAX_GROUP_CHANNELS; i++) {
    ChannelDetails ch;
    if (g_node->getChannel(i, ch) && ch.name[0]) m->action(channelName(i), [onChannel, i] { onChannel(i); nav.pop(); });
  }
  nav.push(m);
}

}  // namespace sendto
