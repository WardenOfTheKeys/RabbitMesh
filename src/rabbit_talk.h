// What the Neon Rabbit says (RabbitMesh). Same kinds, same 28-character bubble and the
// same no-repeat decks as the sasquatch's lines in squatch_talk.h, which picks these
// when the theme's scene is SCENE_NEONRABBIT. Included by squatch_talk.h inside
// namespace talk.

static const char* const R_SHAKE_L[] = {
  "Whoa! Signal jitter!", "Easy on the chassis.", "My ears just rebooted.", "Turbulence in the grid.",
  "Did we hit a speed bump?", "Gyro says: rude.", "Careful, I'm wetware.", "That scrambled my cache.",
  "Hop first, shake later.", "Packets everywhere now.", "Stabilizers offline!", "Hey, I was mid-hop!",
  "Earthquake or hacker?", "Rain's bad enough.", "Shaken, not encrypted."};
static const char* const R_HARD_L[] = {
  "SYSTEM SHOCK!", "Put me DOWN, choom!", "Ears! Mind the ears!", "Kernel panic! Panic!",
  "Too many g's!", "Blender mode? Really?", "My visor's cracked!", "AAAH! Abort! Abort!"};
static const char* const R_AGAIN_L[] = {
  "Okay, I'm awake! Awake!", "Fine. Fully booted.", "You're a menace.", "Again? I'll file a bug.",
  "Seeing double rabbits."};
static const char* const R_MORN_L[] = {
  "Morning. Neon's still on.", "Coffee. Then carrots.", "Grid's quiet. For now.", "Rise and route.",
  "Up early? Me too.", "Sun's up. Visor down.", "Morning sync complete.", "New day, new hops."};
static const char* const R_DAY_L[] = {
  "Hey choom!", "Mesh is humming today.", "Want to go wardriving?", "Repeaters say hi.",
  "Nice weather for packets.", "Ready when you are.", "Scanning the streets.", "Hop to it!"};
static const char* const R_EVE_L[] = {
  "City lights are on.", "Evening, runner.", "Neon hours begin.", "Good night for a drive.",
  "Rain's rolling in.", "Signs are flickering on.", "Prime time for packets."};
static const char* const R_LATE_L[] = {
  "Night owl, huh?", "Still jacked in?", "The grid never sleeps.", "Only us and repeaters.",
  "Go to bed, choom.", "Late shift again?", "*yawn* ...low power."};
static const char* const R_MSG_L[] = {
  "Incoming transmission!", "Somebody pinged you!", "New message, choom!", "Packet with your name!",
  "Mail's in!", "Ears up: a message!"};
static const char* const R_PLUG_L[] = {
  "Power! Sweet power.", "Charging. Mmm, volts.", "Jacked in. Thanks!", "Ears tingling. Good.",
  "Fueling up.", "Battery go brrr."};
static const char* const R_LOW_L[] = {
  "Running on fumes...", "Need a charge, choom.", "Battery's crashing.", "Visor dimming...",
  "Plug me in? Please?", "Low power mode..."};
static const char* const R_LEAN_L[] = {
  "Whoa, tilt warning.", "Gravity's glitching.", "Hold me level, choom.", "I'm sliding!"};
static const char* const R_POKE_L[] = {
  "Boop received.", "Hey! That's my nose.", "Ping! Pong!", "Touch input logged.",
  "Hi there!", "You rang?", "Ears up!", "Easy, that's a visor."};
static const char* const R_POKE2_L[] = {
  "Stop poking the rabbit!", "Rate limited. Back off.", "Okay, that's spam.", "Too many boops!"};

#define TALK_SET(a) {a, (uint8_t)(sizeof(a) / sizeof(a[0]))}
static const Set RABBIT_SETS[KIND_COUNT] = {
  TALK_SET(R_SHAKE_L), TALK_SET(R_HARD_L), TALK_SET(R_AGAIN_L), TALK_SET(R_MORN_L), TALK_SET(R_DAY_L),
  TALK_SET(R_EVE_L), TALK_SET(R_LATE_L), TALK_SET(R_MSG_L), TALK_SET(R_PLUG_L), TALK_SET(R_LOW_L), TALK_SET(R_LEAN_L),
  TALK_SET(R_POKE_L), TALK_SET(R_POKE2_L)};
#undef TALK_SET

// Now and then, instead of his usual line, one of these: about one line in 25, only for lines
// with no news in them (the time-of-day lines and a poke), so it never covers a message, a low
// battery or being shaken.
static const char* const R_RARE_L[] = {
  "Where is Shiftylab?", "Anyone seen Shiftylab?", "Shiftylab, you on mesh?",
  "DC757 roll call: Shiftylab?", "Ping Shiftylab for me?"};
constexpr uint8_t RARE_ODDS = 25;
inline bool rabbitChatKind(uint8_t k) { return k == MORNING || k == DAY || k == EVENING || k == LATE || k == POKE; }

// Each theme's own lines, for greetings and pokes (rabbitChatKind): half the time in Red Team and
// Blue Team (they are the theme), a third of the time on a holiday. And now and then (RARE_ODDS)
// the Shiftylab roll call, in the theme's own words as often as the plain ones.
static const char* const R_RED_L[] = {
  "Shh. We're in scope.", "Who left SSH open?", "Password123? Classic.", "Red team, ready team.",
  "Phish? I prefer carrots.", "Pivoting to the kitchen.", "Root before breakfast.", "Exfil: one (1) carrot.",
  "Stealth mode: ears down.", "Read the scope. Twice.", "Tailgating the packets.", "Badge cloned. Kidding.",
  "Lockpicks? Never met 'em.", "Persistence: I'm a rabbit."};
static const char* const R_RED_RARE[] = {"Shiftylab: still in scope?", "Shiftylab owes me a shell.", "Got creds for Shiftylab?"};
static const char* const R_BLUE_L[] = {
  "SOC's quiet. Too quiet.", "Patch Tuesday again?", "Logs don't lie, choom.", "Alert fatigue is real.",
  "Coffee, then triage.", "Who clicked the link?", "Firewall: still a wall.", "MFA or no carrots.",
  "False positive. Again.", "SIEM says hi.", "Ticket closed. Hop!", "Rotating keys and ears.",
  "Least privilege, max hop.", "Blue team: no sleep."};
static const char* const R_BLUE_RARE[] = {"Alert: Shiftylab went dark.", "Shiftylab: unknown device?", "Open a ticket: Shiftylab."};
static const char* const R_HAL_L[] = {
  "Trick or treat, choom!", "Spooky packets tonight.", "Boo! Did I scare you?", "Ghosts on the mesh...",
  "Ears up: something moved.", "This mesh is haunted.", "Candy for packets?", "Zombie node detected.",
  "Costume: a repeater.", "The moon's huge tonight.", "Beware the dead zone.", "Bats in the antenna."};
static const char* const R_HAL_RARE[] = {"Shiftylab ghosted us.", "Is Shiftylab a ghost now?"};
static const char* const R_THX_L[] = {
  "Grateful for repeaters.", "Pass the carrots, choom.", "Thankful for good SNR.", "Happy Thanksgiving!",
  "Gobble gobble, choom.", "Stuffed. Like a buffer.", "Leftovers for days.", "Carrot casserole?",
  "Pie first. Packets after.", "Grateful for 4 hops.", "Turkey nap: low power."};
static const char* const R_THX_RARE[] = {"Save Shiftylab a plate?", "Shiftylab: pie or packets?"};
static const char* const R_XMS_L[] = {
  "Merry Christmas, choom!", "Snow on the antennas.", "Jingle all the packets.", "Ho ho hop!",
  "Deck the mesh!", "Naughty or nice node?", "All I want is SNR.", "Elves run the repeaters.",
  "Silent night, busy mesh.", "Unwrap your messages!", "Sleigh bells, LoRa bells."};
static const char* const R_XMS_RARE[] = {"Shiftylab: naughty list?", "Shiftylab's gift: a node?"};
static const char* const R_NYR_L[] = {
  "Happy New Year, choom!", "New year, new hops.", "3... 2... 1... Hop!", "Resolution: more nodes.",
  "Auld lang syne, choom.", "Champagne for repeaters!", "Same mesh, new year.", "Midnight hop incoming!",
  "Confetti in my ears.", "Year of the rabbit? Yes."};
static const char* const R_NYR_RARE[] = {"Shiftylab: missed midnight?", "Shiftylab's resolution: mesh"};
static const char* const R_EAS_L[] = {
  "Happy Easter!", "Found any eggs yet?", "Easter bunny on duty.", "Egg hunt: still looking.",
  "Hop season is open.", "Not that kind of bunny.", "Eggs-cellent signal.", "Chocolate? For me?",
  "Basket full of packets.", "Hunting eggs and nodes.", "Peeps on the mesh."};
static const char* const R_EAS_RARE[] = {"Shiftylab hid the eggs?", "Shiftylab took my basket!"};
static const char* const R_JUL_L[] = {
  "Happy 4th of July!", "Fireworks on the grid!", "Red, white and packets.", "Light up the mesh!",
  "Boom! New repeater!", "Sparklers and packets.", "Grill's on. Mesh too.", "Land of the free mesh.",
  "Ears plugged. Fireworks.", "Hot dogs, hot nodes.", "Ooooh. Aaaah. Packets."};
static const char* const R_JUL_RARE[] = {"Shiftylab brought sparklers?", "Shiftylab: BBQ or mesh?"};

struct ThemeTalk { uint8_t scene; Set lines; Set rare; uint8_t oneIn; };   // oneIn: how often its own lines come
#define TS(a) {a, (uint8_t)(sizeof(a) / sizeof(a[0]))}
static const ThemeTalk THEME_TALK[] = {
  {SCENE_REDTEAM, TS(R_RED_L), TS(R_RED_RARE), 2},     {SCENE_BLUETEAM, TS(R_BLUE_L), TS(R_BLUE_RARE), 2},
  {SCENE_RHALLOWEEN, TS(R_HAL_L), TS(R_HAL_RARE), 3},  {SCENE_RTHANKS, TS(R_THX_L), TS(R_THX_RARE), 3},
  {SCENE_RXMAS, TS(R_XMS_L), TS(R_XMS_RARE), 3},       {SCENE_RNEWYEAR, TS(R_NYR_L), TS(R_NYR_RARE), 3},
  {SCENE_REASTER, TS(R_EAS_L), TS(R_EAS_RARE), 3},     {SCENE_RJULY4, TS(R_JUL_L), TS(R_JUL_RARE), 3}};
#undef TS
inline const ThemeTalk* themeTalk(uint8_t scene) {
  for (const auto& tt : THEME_TALK) if (tt.scene == scene) return &tt;
  return nullptr;                                  // the Neon Rabbit: its lines are the usual ones
}

// ---- the owner's birthday (Settings > Display > my birthday; holiday_core.h birthdayToday) ----
// On the day, half of what the rabbit says to greet you or when poked is a birthday line, in
// the theme's own voice.
static const char* const R_BD_NEON[] = {
  "HBD, choom! You leveled up.", "Another year, zero patches.", "cake.exe is running.",
  "Old enough for chrome now.", "Birthday mode: overclocked.", "Make a wish. I'll mesh it.",
  "Age is just a hop count.", "Neon cake. No DRM.", "Candles beat my battery.",
  "Born to mesh, forced to age.", "Firmware update: you v.NEXT", "Your RAM's fine. Mostly.",
  "I'd bake, but I'm a pixel."};
static const char* const R_BD_REDTEAM[] = {
  "Scope today: the cake.", "Pwned another year. HBD!", "Cake exfil in progress.",
  "Phished you a present.", "Found your age in a dump.", "Priv esc: +1 year.",
  "Brute-forced the candles.", "Social-engineered a party.", "Persistence: one more year.",
  "Lateral move to the cake.", "Your gift is a 0-day. Jk.", "Rules of engagement: eat."};
static const char* const R_BD_BLUETEAM[] = {
  "Alert: user aged +1 year.", "Birthday: true positive.", "Cake OK'd by change board.",
  "Incident: too many candles.", "Logged: you got older.", "Patched you to a new ver.",
  "Ticket: eat cake. Closed.", "SIEM flagged a party.", "MFA on the cake: you only.",
  "Retention: you, +1 year.", "Least privilege, max cake.", "Zero trust. Except cake."};
static const char* const R_BD_RHALLOWEEN[] = {
  "HBD, you old bag of bones!", "One year closer to ghost.", "Your cake is haunted.",
  "Candles or a bonfire?", "Creepin' it real. HBD!", "Still not a zombie. Nice.",
  "The crypt sends regards.", "Bones creak? It's cake day.", "I carved you a cake.",
  "Aged like a cursed wine.", "Boo! You're older!", "Witch way to the cake?"};
static const char* const R_BD_RTHANKS[] = {
  "Thankful you got born. HBD!", "Birthday AND leftovers?!", "Stuffing, cake, then nap.",
  "Gobble gobble, you're old.", "Pie with a candle counts.", "Stretchy pants: party mode.",
  "Pass the gravy and cake.", "The turkey sang. Badly.", "Grateful for cake. And you.",
  "Carve the cake. Not me."};
static const char* const R_BD_RXMAS[] = {
  "HBD! Santa's jealous.", "Combo gift? Classic scam.", "Ho ho... HBD, actually!",
  "The elves baked you a cake.", "Naughty list? Not today.", "Sleigh the cake!",
  "Fruitcake. As a joke. HBD!", "Older than the tree now.", "Jingle bells, you got old.",
  "Rudolph lit your candles.", "Born in the gift rush. Oof."};
static const char* const R_BD_RNEWYEAR[] = {
  "New year, older you!", "Countdown to cake: 3, 2, 1!", "Resolution: eat this cake.",
  "The confetti's for you too.", "Ball drop? Candle drop!", "Champagne plus cake. Legend.",
  "You + 1. Happy birthday!", "New year, new candle.", "Midnight cake. No regrets.",
  "Auld lang... birthday!"};
static const char* const R_BD_REASTER[] = {
  "Hoppy birthday!", "Hare today, older tomorrow.", "I hid your gift. Good luck.",
  "Some bunny's having a party.", "Egg-cellent birthday!", "Chocolate bunny? Not me.",
  "Peeps for breakfast. Earned.", "Find the egg. It's cake.", "A basket full of candles.",
  "Born to hop. HBD!", "You're a year more eggy."};
static const char* const R_BD_RJULY4[] = {
  "Land of the free cake!", "Fireworks? For you? Sure.", "Red, white and older.",
  "Independence from adulting.", "Sparklers for candles!", "Freedom tastes like cake.",
  "Uncle Sam says HBD!", "Boom! Another year!", "Grill's hot. Cake's hotter.",
  "Bald eagle brought cake."};
#define BD_SET(a) {a, (uint8_t)(sizeof(a) / sizeof(a[0]))}
struct BirthdayTalk { uint8_t scene; Set lines; };
static const BirthdayTalk BIRTHDAY_TALK[] = {
  {SCENE_NEONRABBIT, BD_SET(R_BD_NEON)},      {SCENE_REDTEAM, BD_SET(R_BD_REDTEAM)},
  {SCENE_BLUETEAM, BD_SET(R_BD_BLUETEAM)},    {SCENE_RHALLOWEEN, BD_SET(R_BD_RHALLOWEEN)},
  {SCENE_RTHANKS, BD_SET(R_BD_RTHANKS)},      {SCENE_RXMAS, BD_SET(R_BD_RXMAS)},
  {SCENE_RNEWYEAR, BD_SET(R_BD_RNEWYEAR)},    {SCENE_REASTER, BD_SET(R_BD_REASTER)},
  {SCENE_RJULY4, BD_SET(R_BD_RJULY4)}};
#undef BD_SET
inline const Set& birthdayTalk(uint8_t scene) {
  for (const auto& b : BIRTHDAY_TALK) if (b.scene == scene) return b.lines;
  return BIRTHDAY_TALK[0].lines;
}
