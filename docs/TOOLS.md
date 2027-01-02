# The tools, in detail

Everything on the T-Deck's **Deck**, what each tool shows, its keys, and what to know before you rely on it. For a quick start, see the [README](../README.md).

**Each tool says what it needs.** The wardrive, WiFi + BT, Watch's camera screen and Drive screens show a live line such as `needs: gps fix ok, sd card NO`, so you can see at a glance why a tool is waiting.

## The Deck

**The front page (T-Deck and M9).** In the nine rabbit themes the Deck opens on a page of six live cards: Drive, Watch, WiFi + BT, Mesh, Radio and Fox Hunt, under a banner with your rabbit, his level and XP. Tap a card, or roll (arrows on the M9) to it and press. A small mint square means that tool is running; a warning triangle on Watch means a tracker may be following you. Tap the rabbit, or move up to the banner and press, for his RabbitMesh page (level, badges and quests). **ALL** (or `+`) opens the full Deck with every tool; it turns into a red warning when an urgent MECP message is waiting or your SOS is on. The letter and number shortcuts below work from the front page too. On the M9 the round List key opens it from anywhere, `h` (or up from the top row, then center) opens the RabbitMesh page, and `l` (or down from the bottom row, then center) opens the full Deck.

The deck is a hub of 15 tiles, three across. Each tile shows a live figure and its shortcut letter, and tools running in the background pulse. Open it with `t` on the home screen, the **Deck** card or dock button, or Tools > deck. Move with the trackball, tap a tile, or press its letter: `d` drive, `w` wardrive, `b` wifi/bt, `f` flock, `x` fox, `r` rf monitor, `s` spectrum, `a` airtime, `n` radar, `e` mecp, `i` field, `c` sd card, `m` motion, `g` burrow, `o` more (`1`–`9`/`0` open the first ten).

![Deck](rm-ui-tools.png)
![All tools](rm-ui-grid.png)

| Tool | What it shows | Controls |
|---|---|---|
| **Drive** | one press for a drive: starts the trip (with its GPX track), the mesh coverage survey, the WiFi + BT wardrive and the camera warnings; live figures while you drive, and a summary when you stop (time and distance, mesh coverage (how many stops a repeater answered), mesh stops and new repeaters, networks and devices, mapped cameras passed within 300 m (each once), what Watch flagged on this drive, a tracker that may be following you, the files this drive wrote to). The figures are this drive's only: what a tool had counted before you pressed start is left out, and a tool stopped and started on the way loses nothing. Anything already running is left alone; one that can't run beside another is skipped and the page says why. With no camera map on the card the page says so: press `c` while on WiFi to download it before you set off (the drive's WiFi + BT log needs the same radio) | press: start / stop and see the summary; on the summary, press: what was found; `c`: get the camera map |
| **RF Monitor** | RSSI, noise floor, link margin (SNR above what your spreading factor still decodes), packets a minute; a signal chart with the noise floor dashed under it; the latest packets; pick one with up/down and press for what it was: who sent it (an advert's or a message's sender, named from your contacts), the repeater it came through, hops, signal and margin, time on air | press: full packet sniffer, `l`: packet log to SD on/off |
| **Airtime** | channel load over 1 min and 10 min, the peak, your own share; 10 minutes of bars, heard vs sent; the EU duty-cycle limit when you're on 863–870 MHz; what one packet costs on the air | |
| **Radar** (Nearby) | every contact with a position on a sweeping scope round you, north up, repeaters as triangles; nearest first with distance and bearing; past the edge shown as a ring on the rim | roll up/down: pick, left/right or `z`/`x`: range, press: contact details |
| **Spectrum** | a swept analyzer: 160 frequencies across 2, 8 or 24 MHz around the mesh channel, each read through a 62.5 kHz filter; the live trace, a peak hold that sinks 1 dB a sweep, the mesh channel marked, a cursor readout, and a waterfall of the last 36 sweeps | left/right: cursor, up/down or `z`/`x`: span, press: hold (gives the mesh its radio back), `c`: centre on cursor, `m`: centre on mesh, `p`: clear peaks |
| **MECP** | write: severity, up to 8 codes from 12 categories, people, your GPS position, a note, who it goes to (a channel or one person); shows the exact text and its length before sending; a MAYDAY asks once more. Inbox: every MECP line in your chats, decoded, newest first, coloured by severity | inbox: press opens the position on the map |
| **Fox hunt** | find a transmitter by walking toward it: a smoothed signal meter with the peak marked, stronger / weaker / steady, and a Geiger-counter click that speeds up and rises as you close in. **Any signal** (LoRa): every mesh packet heard, and the mesh carries on. When nothing has been heard for 15 s it pings what's in range (one zero-hop question that only repeaters in direct range hear and answer once, never passed on), and a press pings now, so a quiet mesh still gives readings. **Repeater** (LoRa) pings one repeater, room or sensor zero-hop every 8 s and follows its answers, saying when it doesn't answer. **WiFi** lists the networks in range, strongest first; pick one and the T-Deck reads just that access point, by its address on its channel, about once a second, on a WiFi scale (-95 to -30 dBm). **Bluetooth** does the same for a Bluetooth device, by its address, listening a second at a time (passive: nothing is sent); devices on a fixed address are listed first, because a phone's random address changes every few minutes. **From Watch or the Flock camera view**, *walk it down* follows any single find: a camera or sensor, a tag, a drone. What isn't a WiFi network (a camera looking for WiFi, a drone) never shows in a scan, so it is followed by listening for its own frames: on the channel it was heard on, then round all of them if it goes quiet. That needs the device's own WiFi off, and it says so. A tag that changes its address is picked up again when exactly one new tag of its kind turns up; with several it doesn't guess, and a press lists them. A running WiFi + BT wardrive, and Watch's listening, pause while you follow something and carry on after. Walking with a GPS fix, it also says **which way is stronger**: it fits the signal against where each reading was taken, and once you've covered 15 m or so and turned a corner, an arrow points the way relative to where you're walking (up = straight ahead), in words too ("GO AHEAD-RIGHT"). Until then it says what it's waiting for | `m` or tap a tab: mode, press: look for repeaters / list wifi networks, left/right: pick one, `s`: sound, `p`: reset peak |
| **WiFi + BT** | classic wardriving with the ESP32's own radio, beside the mesh: WiFi access points every 8 s and Bluetooth LE devices (a 3 s listen every 10 s), each logged with the GPS position to a WiGLE CSV that uploads to wigle.net as it is; live counts of what's in range and what's been logged, open networks, and the latest names. A Bluetooth device that sends no name shows who made it, from the maker's Bluetooth ID it sends ("Apple, no name"; "Nordic chip, no name" when the ID is the chip maker's), and a WiFi network that hides its name shows "(hidden network)". It scans with or without a GPS fix and with or without an SD card, but logs only with both. Each entry in the live view shows its MAC address (and channel); a Bluetooth device on a random address says so. **Follow one** (in its menu) lists what it saw in the last two minutes, strongest first: pick one and the fox hunt opens locked on it, with the meter and the direction arrow | menu: start/stop, live view, follow one, WiFi and BLE on/off |
| **Watch** | what's around you on WiFi and Bluetooth, in seven groups: **surveillance** (Flock and other plate readers, police body cams and other Axon gear), **sound sensors** (gunshot microphones: Flock Raven, ShotSpotter; counted apart, as they aren't cameras), **trackers** (AirTag and Find My, Samsung SmartTag, Find Hub, Tile, Chipolo, and any tag announcing it's away from its owner), **room check** (security, mini and dash cameras, Ring, camera glasses, smart speakers, shop beacons), **hacking tools** (Flipper Zero, Pwnagotchi, WiFi Pineapple, deauthers; bursts of deauth frames and possible evil-twin networks), **drones** (Remote ID, with the drone's and the pilot's position, and drone makers' radios) and **serial modules** (cheap radio modules that are in hobby gear, and in some card skimmers). The **skimmer check** is for the pump or ATM in front of you: it listens (Bluetooth half the time) and ranks what it hears by closeness, with a verdict: *check the reader* (a factory-named serial module right at this spot), *check around* (one nearby), *likely a gadget* (only a sign that plenty of bulbs and plugs have too), or *nothing heard* after 20 seconds, which is **not** proof it's safe. If Bluetooth isn't really being listened to, it says so and the seconds don't count. What isn't certain is called *possible*. Each find has a page: what it is, whose, how sure (from an exact signature, a maker's registered prefix, or only a name), its address and signal, and **walk it down** (the fox hunt, locked on it). A **tracker that seems to be following you** (heard at several places far apart, while you move) gets an alert and a red FOLLOWING; see below. It hears through the listener (below) and through the WiFi + BT wardrive's scans, so it works while you wardrive or drive too. The list is **cumulative** — it remembers every device heard while the device is powered on (that's how it spots something that keeps turning up across your route), so the same gear you heard on an earlier run is still there on the next. **Clear the list (start fresh)** in the menu forgets everyone heard so far and zeroes the counts (your tags, settings and the SD log are kept) | menu: listen on/off, watch live, clear the list, the seven groups, alerts per group, sounds, finds on the map; the Flock camera view and camera map below |
| **Flock cameras** (in Watch) | finds Flock Safety ALPR cameras two ways and checks one against the other: a camera map on the SD card (warns as you come within 300 m, with the way it faces and who runs it, while the screen is on or a trip, Drive or wardrive is running, so it doesn't keep the GPS on in your pocket), and the radio listening for what the cameras send. The camera's own signature within 150 m of a mapped camera: *it fits*. The same with nothing mapped near: *not on the map*; go and look, and add it to OpenStreetMap if it's there. A weak match near a mapped camera stays a weak match (*could be it*): the laptop in the next car is near the camera too. Something heard at places 600 m or more apart is **riding with you** (a dash cam, a hotspot in your car on the same kind of radio): it is greyed out, gets no alarm and comes last for the meter. The surest one heard drives the meter, and the Geiger click when it is at least a possible camera. While it follows one, walking or driving with a GPS fix, it says which way it is stronger, as the fox hunt does. Like the map's tiles, the camera map comes by itself: whenever the T-Deck is on WiFi with a position (a GPS fix or a saved one), it downloads the map the first time and refreshes it once a day (Settings > WiFi > *download map data on wifi*, on by default, switches both off). "Update camera map" gets it now, turning the T-Deck's WiFi on by itself if you have a network saved, and off again after | menu: live view, listen on/off, update camera map, radius, US/Canada, approach warnings, sounds |
| **Wardrive** | the mesh coverage survey: see [Wardrive](#wardrive-mesh-coverage) below | menu: start/stop, live view, show coverage, review a run (a summary; press for its map) |
| **Field** | range test (a discover every few seconds, logged), SOS (a call for help to a channel or one person every 5 minutes, after a 20-second countdown you can cancel), breadcrumb trail (with a way back to the start) | menu |
| **SD card** | a card that's in but can't be read (exFAT, or a Mac format) says so and offers to format it as FAT32; how full the card is; what each tool saved (files and size per folder); the files newest first; a look at the start of one; delete a file or a folder's logs (each asks first) | press: open, backspace: back |
| **Motion** | WiFi sensing: is anyone moving in the room? It reads how your WiFi router's signal reaches the device across 51 sub-channels (the WiFi chip's channel state information) and spots the ripples a person walking makes. It learns the still room for 30 s, then says **STILL** or **MOTION** in the middle of a radar scope: when something moves, rings pulse out from the centre, faster and brighter the stronger the movement. Beside it, a level bar (the white line is where movement starts), the last minute (a bar a second) and a count of how often; a jingle when movement starts. **It can't tell which way:** the T-Deck has one WiFi antenna, which can tell that something moved but not where, so the rings go out all round See below | `c` or press: learn the room again, `s`: sound |
| **Burrow** | the games and fun page: see [The Burrow](#the-burrow) below | tap one, press its number (`1`-`7`), or move and press |
| **More** | the full Tools list (Discover, GPS, settings and the rest) | |


![Drive, live data, summary and list with example values](rm-ui-drive.png)

**What was found, on the device.** The Drive summary (press), the WiFi + BT menu (*what was found*) and the SD card viewer (a file in the wigle folder: *see what was found*) open a list of everything in a WiFi + BT log, so you don't have to take the card out (the ThinkNode M9's doesn't come out easily). Three tabs: **WiFi** (every network), **Open** (only the ones with no password) and **Bluetooth**, each strongest first, one entry per address however often it was logged. Each row shows the lock (OPEN, WEP, WPA2, WPA2/3, enterprise...), channel, how many times it was logged and when it was first seen. Press one for its address, channel and frequency, best signal, where the strongest reading was, the maker (Bluetooth) and what Watch made of it. `m` or left/right: next tab (`w`, `o`, `b` pick one), up/down: pick, press: details. A big log is read a little at a time, so the mesh carries on meanwhile; up to 6000 addresses are listed.

| WiFi | Open only |
|---|---|
| ![found](tool-finds.png) | ![open](tool-finds-open.png) |

**Motion, what to know.**
- **Needs your WiFi:** join a network first (Settings > WiFi). While it runs it pings the router 20 times a second so there's always something to read; that stops when you leave the page.
- **It's a guess, not an alarm system.** Set the device down and leave it still: moving it, or the router, looks like movement. It works best in a quiet room between you and the router; a fan, a pet, a busy network or a router that changes channel can trigger it, and a thick wall can hide someone. If it keeps calling movement in an empty room, press `c` to learn the room again.
- **Shares the WiFi radio:** it won't run while Watch is listening or the WiFi/BT wardrive is on, and says which to stop. The mesh and the phone app carry on.
- **Only movement:** the [RuView](https://github.com/ruvnet/ruview) project (MIT) this follows also reads breathing, heart rate and body pose, but that takes a computer doing the sums and several sensors; one handheld can only tell still from moving. Nothing is logged or sent anywhere.

![Motion](tool-motion.png)

**RabbitMesh — your rabbit's level, badges and quests.** Tools > *RabbitMesh - level & badges*. The rabbit earns XP for what the Deck tools **hear** — never for transmitting anything. New WiFi networks and Bluetooth devices, cameras and trackers Watch spots, new mesh repeaters and contacts, miles wardriven, messages you send: each gives a little XP, the rabbit levels up (with a chime), and badges pop as you hit milestones. Three tabs:

- **Rabbit** — the rabbit himself, in a scene for the theme you're using, with the time, your level, XP and his mood. The mood follows how much XP you've earned in the last minute: sleepy, calm, curious or excited, and his face shows it. Tap him for a reaction (up or down on the M9); the six holiday themes put on a short show when you open the page (a ghost in a pumpkin, a turkey, a snowman in a gift, a countdown and fireworks, a hatching chick, a rocket). On your own birthday (Settings > Display > My birthday) he does it by himself. Press the trackball (the center key on the M9), or tap Stats, for the numbers.
- **Stats** — your level, the XP bar to the next one, the rabbit's mood (it perks up when it's hearing a lot), and your running tallies.
- **Badges** — 22 to earn (e.g. "Nosy Rabbit: hear 100 networks", "Not Today: catch a tracker following you"), ticked as you get them.
- **Quests** — three each day, easy/medium/hard, that refresh at midnight; finishing one gives bonus XP.

It all runs off the passive tools you're already using, so just driving and listening levels you up. Nothing is logged or sent; your level is kept on the device. Idea borrowed from the game layer of [M5PORKCHOP](https://github.com/0ct0sec/M5PORKCHOP) — the recon, the rabbit way (no attacks).

| The rabbit | Quests |
|---|---|
| ![RabbitMesh](rm-ui-stats.png) | ![quests](rm-ui-quests.png) |

**Packet log.** `l` on the RF Monitor writes every packet heard or sent to `/rabbit/packets/pk-<date>-<time>.csv`: `time_utc,uptime_ms,dir,type,route,hops,len,rssi_dbm,snr_db,lat,lon`. The RF Monitor's header shows LOG and the count while it runs.

**WiFi + BT wardrive, what to know.**
- **Log:** `/rabbit/wigle/wigle-<date>-<time>.csv`, in WiGLE's published CSV format 1.6 (checked against [api.wigle.net/csvFormat.html](https://api.wigle.net/csvFormat.html)): the 14 columns, `Misc [LE]` and the Bluetooth manufacturer id for BLE rows, channel and centre frequency for WiFi, and the pre-header naming RabbitMesh's version, the T-Deck and the ESP-IDF release. Nothing is logged without a GPS fix and a UTC time.
- **No junk rows:** a transmitter is logged when first seen, and again only after a minute *and* 50 m of travel, so a parked T-Deck doesn't write the same networks over and over. Accuracy is the GPS's HDOP × 5 m (a cautious guess from the satellite count if it isn't reported).
- **No WiGLE API:** RabbitMesh never contacts WiGLE: no API calls, no account, no automatic upload. It only writes the file; you upload it yourself at wigle.net (Uploads), under WiGLE's end-user agreement.
- **WiFi radio:** it's shared with the T-Deck's WiFi setting (Settings > WiFi, used for the clock and the camera map). With that WiFi off, the wardrive switches the radio on just to scan and off again after. With it on and still joining a network, a scan can't start, so it tries again a couple of seconds later.
- **Bluetooth:** passive (listen only), beside MeshCore's Bluetooth link to the phone app.
- **What's in the file:** network names, MAC addresses and device names that nearby equipment broadcasts publicly. Uploading it to WiGLE, or not, is up to you.

**Watch, what to know.**
- **Where the signatures come from:** [SquachWatch-CYD](https://github.com/skizzophrenic/SquachWatch-CYD) (GPL-3.0), whose `docs/DETECTIONS.md` gives every source. Every prefix in it is checked against the IEEE registry, and graded: *high* when the block, UUID or company id belongs to the maker of that very product (or the pattern is exact, like a Flipper's service UUID or a Pwnagotchi's own beacon), *medium* when it belongs to a wider parent (Amazon owns Ring and every Kindle), *low* for module makers in everything, addresses anyone can set, and names anyone can type. Each find's page says which.
- **Not every Apple frame is a tag:** iPhones, iPads, Macs and AirPods send the same Find My frames as an AirTag. Bits in them say what is sending and whether it's away from its owner, and Watch goes by those (as [AirGuard](https://github.com/seemoo-lab/AirGuard) and SquachWatch do): an *AirTag*, or a *Find My tag* of another brand, and no phones or headphones. Android phones that send the Find Hub frame are left out the same way, and a SmartTag's own state says whether its owner is near.
- **Following you:** a tracker heard at places at least 400 m apart, over minutes. Apple's and Google's tags say whether their owner's phone is near; one with its owner (yours in your bag, a friend's keys) isn't counted, as with Apple's and Google's own unwanted-tracking alerts. One away from its owner counts at 2 places over 5 minutes; tags that don't say (Tile, SmartTag) at 3 places over 10 minutes. It needs a GPS fix to know you've moved. Mark your own as **mine** to silence it. A tracker that's following someone keeps the same address for hours, which is what makes this work; one with its owner changes it every quarter of an hour.
- **On the map:** each find heard while you had a GPS fix is marked on the map where you were when it was heard (up to its last four places), with a symbol for its kind, in its group's colour: a camera for surveillance, a microphone for a sound sensor, a ringed dot for a tracker, an eye for the room check, a warning triangle for hacking tools and serial modules, four rotors for a drone. A tracker that may be following you is red, with a red ring, and its places are joined by a dashed red line. Mapped plate readers round you (from the camera map) show as a hollow orange camera with a line the way it faces. **Tap a symbol** to see what it is: a card at the bottom says what was found and how long ago (and FOLLOWING if it may be following you), and a tap on the card opens its Watch page. A mapped camera's card says its maker and the way it faces, and a tap on it says who runs it. A contact's name, or a contact's dot that's nearer your finger, still picks the contact. Your own gear isn't shown. Finds are kept for the session (and in Watch's log on the card), so a restart clears them from the map. Switch them off with *finds on the map* in Watch's menu.
- **Alerts** (Watch menu): surveillance gear, sound sensors and hacking tools at medium confidence or better, every burst of deauth frames and possible evil twin (one network name from two makers' radios, one open and one locked, heard within half a minute: it can be a shop's guest network), every drone's Remote ID, and a tracker following you; each group can be switched off. The room check is a list to look at, with no alarm: cameras and speakers are everywhere.
- **What needs the listener:** deauth floods, Pwnagotchis, drones' WiFi Remote ID and cameras that are only talking to their own network (their frames, not a network name) are only heard while listening (Watch > listen on/off). The wardrive's scans see networks and Bluetooth adverts, which is enough for trackers, glasses, Flippers, Bluetooth Remote ID, camera hotspots and evil twins.
- **Heard here before** (cameras and sound sensors, on a find's page): each spot where one is heard is kept, with the day. The same one in the same place (within 400 m) on another day is a sign it's fixed there; heard 800 m or more away, it moves about. It takes a GPS fix and a set clock, and another date at least 4 hours on. It's a hint and never raises how sure a match is: a neighbour's laptop is in the same place every day too, and a weak match says so.
- **What is it?** (same page): when you can see it, say *yes, it's a camera*, *it's a sound sensor* or *not a camera*. Your answer stays with that one device: a confirmed one is called that, counts, alerts and stays on the map; a "not a camera" is left out of all of them. If you're near it with a GPS fix, where you stand is what's marked. *What you've checked* in Watch's menu lists them, to change or forget. Both are kept in `/rabbit/watch/spots.csv` on the SD card only (`mac,radio,kind,you_said,days,moves,lat,lon,last_day,last_time`): it holds places you've been, so look before you share it. Nothing is sent anywhere.
- **Drones:** Remote ID is the licence plate most drones must send. It's read from Bluetooth and from WiFi (beacons and NAN), and so is DJI's own older WiFi version. A find shows the serial, the kind of aircraft and whether it's flying, where the drone is from you, its height, speed and heading, and the **pilot's** place; when the drone only sends where it took off, it's called that and not the pilot. One drone heard several ways is one row and one alert, and it's drawn on the map where it says it is. *Walk it down* follows the radio, and shows what the drone says beside the meter. **It's the drone's own word: Remote ID can be faked.** With no ID, a drone maker's radio is only a *possible drone* (it may be the controller, goggles or a handheld camera), with no alarm. What can't be heard: drones with no Remote ID or with it off, those that send it only on Bluetooth's long range, and DJI's OcuSync link. The wardrive hears Bluetooth ones only; *listen on* hears both.
- **Skimmers:** the old ones use Classic Bluetooth (HC-05/HC-06), which the T-Deck's chip (ESP32-S3: Bluetooth LE only) can't hear. Newer ones carry a Bluetooth LE serial module (HM-10, HC-08, JDY, MLT-BT05, CC41-A) or an ESP8266/ESP32 WiFi hotspot for the thief to download from, usually left at the factory settings: the default name is what the check looks for. The modules' serial service (0xFFE0) with no such name, and the chip's default hotspot (`ESP_1A2B3C`, `AI-THINKER_…`), are in so many bulbs, scales and plugs that they only make *likely a gadget*. Nordic's UART service isn't a sign at all: every MeshCore and Meshtastic radio sends it. Hobby gear uses the same modules, so a find is a reason to look, not proof; how close it is (strong enough to be inside the pump you're at) is what makes it suspect. Skimmers that send by cellular, or have no radio, can't be heard by any radio check. So silence is never an all-clear: pull at the reader, and pay inside if anything's loose. Serial modules don't alarm elsewhere unless you switch that on.
- **Not here:** SquachWatch's LoRa decoders (the T-Deck's LoRa radio is the mesh's).
- **The log:** `/rabbit/watch/watch-<date>-<time>.csv`: `time_utc,lat,lon,group,kind,whose,confidence,mac,radio,name,rssi_dbm,channel,away,following,note`, a row when something is first heard, when it's recognised better, when a tracker starts to look like it's following, and again after a minute.

**Flock cameras, what to know.**
- **The map** comes from OpenStreetMap, where the DeFlock community maps ALPRs, via the [deflock-data](https://github.com/flockhopper3/deflock-data) project's daily static file (about 147,000 cameras in the US). "Update camera map" downloads it over WiFi (Settings > WiFi; about 4 MB, gzip) **at most once a day**, keeps the cameras within the radius you pick (50-500 km) round your GPS position (or, indoors with no fix, your saved position), and writes `/rabbit/alpr/cameras.bin`. It never uses the Overpass API: one static file for everyone, so it adds nothing to that overloaded service however many people run RabbitMesh. Map data © OpenStreetMap contributors, ODbL.
- **A bigger map** (a whole state, or the country): run `tools/alpr_extract.py` on a computer (Python 3, nothing to install) and copy its `cameras.bin` to the card. It makes the same file as the T-Deck, byte for byte, and also fetches the file at most once every 20 hours. `python3 tools/alpr_extract.py --help` for the options.
- **The radio** listens (promiscuous, receive-only: nothing is ever sent at a camera) for the cameras' WiFi probe requests, with the signatures and confidence tiers of [flock-you](https://github.com/colonelpanichacks/flock-you): a prefix + wildcard probe + the drive-tested fingerprint, a prefix + wildcard probe, the prefix only, an echo (an access point answering one; the weakest). Per that research the cameras' own WiFi network went away around December 2025 and their Bluetooth went quiet in the spring, which is why the probe requests are what it listens for. **Laptops aren't cameras:** of the 31 prefixes, one (`B4:1E:52`) is Flock Safety's own in the IEEE registry (checked again in January 2027). 22 are Liteon's, and the rest belong to USI, Silicon Labs and Atheros, or to nobody: makers whose radios sit in laptops, printers and smart gadgets. Every laptop looking for WiFi sends wildcard probes too. So there are three grades (`flock_core.h` `grade`, with host tests): **the camera's own** (its fingerprint, or Flock's own prefix), in red with an alarm; **possible** (something talking to a Flock radio, the camera radio's factory address, a battery pack's Bluetooth name or service), in amber, no alarm; and **weak** (everything else), muted and called what it is, e.g. *Liteon radio, as in laptops*. Being near a mapped camera never lifts the grade. Hearing nothing doesn't mean there's no camera: many are silent, so the map is the better guide.
- **While listening** the WiFi radio hops channels 11, 6 and 1, and Bluetooth checks run about 20% of the time alongside. The WiFi + BT wardrive must be stopped (they share the radios). With the T-Deck's WiFi on (Settings > WiFi), it listens on **Bluetooth only**, so you stay on your network: trackers, skimmers, body cams, glasses and Flippers still come through; camera probes and deauths need WiFi off.
- **The log:** `/rabbit/flock/flock-<date>-<time>.csv`: `time_utc,lat,lon,mac,tier,how,radio,rssi_dbm,channel,mapped_m,confirmed,maker_only` (`confirmed`: `yes` when the camera's own signature was heard within 150 m of a mapped one; `maker_only`: the maker's name when the hit says no more than that, e.g. `Liteon`), a row when a camera is first heard, when its tier rises, and again after a minute and 50 m.
- **US and Canada only:** that's where the cameras are, and the prefix list won't match anything elsewhere.

Airtime and the monitor's history are collected all the time in the background, so they already have data when you open them. Like the wardrive, Drive's trip keeps the GPS on and carries on with the screen off. A restart ends the drive and its trip (Drive doesn't restart by itself), so the next drive starts from zero; every figure on the Drive page counts that drive only. Trip no longer has its own tile: Drive records the distance, time and GPX track (`/rabbit/tracks/trip-<date>.gpx`). Distances follow the miles/km setting. RabbitMesh doesn't show or keep your speed: your vehicle already shows it, and it tells you nothing about the mesh. Drive shows **mesh coverage** instead: of the stops on the drive, how many a repeater answered.

**Spectrum: what to know.**
- **The mesh pauses while it sweeps.** The radio can only listen on one frequency, so your node can't hear or relay mesh traffic. Anything you send waits in the queue and goes out afterwards. The header says **MESH PAUSED**.
- **Hand-back is automatic.** The radio goes back to the mesh, with its settings restored, when you leave the screen, press **hold**, the display goes dark, or anything covers the screen for more than 1.5 s.
- **It won't start during a survey.** It refuses while a wardrive or range test is running, because those need the radio.
- **It's a coarse instrument.** A full sweep takes about a second. Each bin listens through a 62.5 kHz filter, but the bins are spaced up to 150 kHz apart at the widest span, so a narrow carrier between two bins can be missed. Zoom in to 2 MHz to look closely. It's a radio-hunting and interference tool, not lab equipment.
- **It reads 150–960 MHz**, the SX1262's range, around your mesh channel. `c` re-centres on any frequency the cursor is on.

**MECP alerts.** A MAYDAY or URGENT arriving on any channel, or as a direct message, wakes the screen, shows a 20-second banner (tap it for the inbox), buzzes (on a board with a vibration motor; the T-Deck has none), and plays a short siren, even if that chat is muted. The override can be switched off in the MECP menu. SAFETY and ROUTINE messages arrive like any other message and show up decoded in the inbox. MECP is plain text, so anyone without a decoder still sees a readable `MECP/0/M01 S01 …` line.

| Spectrum | MECP inbox |
|---|---|
| ![spectrum](deck-spectrum.png) | ![mecp](deck-mecp.png) |
| **WiFi + BT** | **Drive summary** |
| ![wifi](tool-wifibt.png) | ![summary](tool-drive-summary.png) |
| **RF Monitor** | **Airtime** |
| ![monitor](deck-monitor.png) | ![airtime](deck-airtime.png) |
| **Radar** | |
| ![radar](deck-radar.png) | |


## Mesh tools

![Mesh tools](mesh-tools.png)

Three of these are rows in **Field** (`i`). **Carrot hogs** opens from **Airtime** (`a`): tap **Who used it?**, or press Center on the M9.

- **Antenna test:** is the new antenna really better? Test antenna A, change it, then test antenna B. It asks nearby repeaters three times and compares only the ones both antennas heard. The rabbit's taller antenna is the better one, and a difference under 1.5 dB is "too close to call". The **GPS** page does the same with satellites, signal and the time to a fix. Results are kept when it's off, so **turn it off before you change an antenna**: sending without one can damage the radio. It won't start during a range test, a wardrive or a spectrum sweep.
- **Repeater watch:** pick up to 8 repeaters. It learns how often each is heard, and tells you when one goes quiet or comes back. It only listens. Quiet can mean the repeater, its battery or the path to you. It says nothing when the whole mesh is quiet, and it needs about a day to be a good judge. Two repeaters whose keys start with the same byte are harder to tell apart, so it then counts only what is surely theirs.
- **Roll call:** sends each person in your group (up to 12) a direct message, "everyone OK?", one at a time. They can answer "ok" from any MeshCore app or device. You see who is OK, who got it but hasn't replied, and who needs checking on. "Help", "hurt", "no" and the like stand out in red. When someone asks you, **I'm OK** answers them. Nothing is sent until you press. It isn't for emergencies: use MECP or SOS.
- **Carrot hogs:** who used the air in the last 10 minutes, as carrots. "Again" counts packets others had already passed on, which is how a mesh works. "In circles" means the same radio sent the same packet twice. A name with "?" is a radio whose packets give only a short name.

## Meshtastic

**Messages** > **New message** > **Meshtastic**, or **Field** (`i`) > **Meshtastic**. Read the public Meshtastic channel and write to it, without giving up MeshCore.

| Choose | On both | Emoji work too |
|---|---|---|
| ![Use both, or visit](meshtastic-start.png) | ![Messages on both](meshtastic.png) | ![Emoji](emoji.png) |

The device has **one LoRa radio**, and the two meshes use different frequencies and speeds, so it can't truly hear both at the same instant. There are two ways to share it:

| | **Use both** | **Visit** |
|---|---|---|
| What it does | stays on MeshCore and peeks at Meshtastic about 15 times a second. When a message is starting there, it stays to hear it, then goes back | moves over for a few minutes (2 to 30), then comes home |
| MeshCore | comes first, but it can miss a message while a Meshtastic one is coming in | hears nothing meanwhile |
| Meshtastic | hears most of it | hears everything |
| Good for | leaving on | a real conversation there |

**How well both works.** Everything here was measured on a computer with made-up traffic, not yet in the field. With one Meshtastic packet a minute, about 98 of 100 MeshCore packets and 95 of 100 Meshtastic ones were heard. On a busy Meshtastic channel (12 a minute) it was about 84 and 74. While you use the screen it peeks less often, so it hears less of Meshtastic. **Options** shows what your own device expects right now, and how often it looks.

- **MeshCore comes first.** It never looks away while a MeshCore packet is arriving, while one is being sent, or while an answer is expected. After a lot of Meshtastic it stays home for a while, so that gets at most about a fifth of the time.
- **Tools come first too.** It pauses while the map, a tool or a game is open, and during a wardrive, a range test, SOS or a packet log, and goes on by itself after.
- **Off until you turn it on.** It then stays on, also after a restart, until you press **Stop**. It keeps the processor awake, so the battery empties faster.
- **New messages** show a quiet banner. One sent only to you alerts like a direct message. *Tell me of messages* in **Options** turns both off.
- **Where it listens:** LongFast for your region (906.875 MHz in the US), worked out from your MeshCore frequency. **Options** has the other speeds and regions: both have to match your neighbours'.
- **Writing:** **Write** sends to everyone on the channel, emoji included. The channel is public, so anyone can read it. Your first message also sends the name you use here; turn **use my name there** off to go as "Rabbit" and a number. "Passed on" means another radio repeated your message. If nobody does, it's sent up to three times.
- **Private messages** sent to you the older way show up in gold and are acknowledged. Newer ones are locked to a key it doesn't have, and it can't send private messages yet.
- **Names:** Meshtastic radios say their names only every few hours, so most start as "Radio" and four characters. In **who's there**, press one to ask.
- **A guest there:** it never passes on what others send, and asks gateways not to put your messages on the internet.

## The Burrow

| | | |
|---|---|---|
| ![The Burrow](burrow.png) | ![Mesh rain](mesh-rain.png) | ![Ringtone maker](ringtones.png) |

Seven things that are only for fun, on both devices. High scores are kept on the device and playing earns a little XP.

| | What | Keys |
|---|---|---|
| **Burrow Breaker** | Eight boards and nine themes. Clear servers for up to a 5× bonus between paddle hits. Steel takes two hits. Carrots give a wide board for 15 seconds (W), multiball (M), slow motion for 10 seconds (S) or another life (+). | Move horizontally and aim vertically before launch. Use T-Deck trackball or M9 arrows. Click or press Center to launch, pause or resume. Tap or drag on T-Deck. S toggles sound. Back exits. |
| **Carrot Snake** | Eat carrots and grow. Hitting a wall or your own tail ends it. | Roll, swipe or arrows steer. Click, tap, Center or `p` pauses. `s`: sound. |
| **Burrow Blocks** | Falling blocks. Fill a line to clear it; four at once earns a carrot. It speeds up by level. | T-Deck: swipe or roll moves, tap turns, space drops. M9: arrows move, Up turns, Center drops. `p` pauses, `s`: sound. |
| **Burrow Sudoku** | Easy, medium or hard. Every puzzle is made on the device. Pencil marks, three hints. It saves itself, so you can come back to it. | Move and type a number, or tap a square and then a number. `n`: pencil, `h`: hint, `0`: clear. |
| **Mesh rain** | The radios you hear, as names falling behind the rabbit. Gold is a message for you. It only listens and sends nothing. | Pick a name with the trackball or arrows, press for its card: signal, hops, when. |
| **Ringtones** | See below. | |
| **Bunny signal** | See below. | |

**Ringtones.** Six are built in and you can keep eight of your own. In the maker, `a` to `g` add notes, `r` a rest, `s` makes the last note sharp, `k` and `l` change the length, `o` the octave, space plays it and Center (or More) has the name, the speed and saving. You can also type or paste a tune as text in **RTTTL**, the format the old Nokia phones made popular, or put text files in `/rabbit/ringtones` on the SD card. *When they play* sets the ringtone for messages, direct messages, @mentions or one person; it's in Settings > Sound and in each contact's menu too. A tune can be sent to a friend as a message, and theirs is saved from the message's menu. Quiet hours and mute apply as always, and any key stops one. The M9 has a buzzer, so it plays one note at a time and sounds thinner than the T-Deck's speaker.

**Bunny signal.** Off until you set it up: a secret phrase, and up to six friends who may use it. When one of them sends you the phrase in a direct message, the screen turns red and a siren sounds for up to 30 seconds, even when muted (you can switch that off). *On my way!* answers them. It then rests for a minute. **It isn't for emergencies:** a mesh message can be late or never arrive. For those, use MECP or SOS.

## Wardrive (mesh coverage)

It runs as a survey. It **probes** rather than listening: a zero-hop discover that every repeater in range answers. A reply proves the link works from where you're standing, and it carries both directions:

- **they hear us**: how well they heard you, i.e. your transmit reach
- **we hear them**: how well you heard them, i.e. your receive reach
- **both ways**: the weaker of the two, the link you can actually use (the default)

What it does:
- **Probe timing:** a probe goes out at most every 15–120 s (default 20 s), sooner once you've moved 25–500 m (default 50 m), and every 1–10 min while parked. With no GPS fix it doesn't probe, since a reply it can't place would waste airtime.
- **Late replies:** if replies arrive after you've moved more than 250 m, or after a stalled loop, they're dropped rather than put on the map in the wrong place.
- **Log file:** each run goes to `/rabbit/wardrive/wd-<date>-<time>.csv` on the SD card:
  `time_utc,lat,lon,alt_m,sats,drift_m,type,name,key,they_hear_us_db,we_hear_them_db,rssi_dbm`.
  A probe nobody answered gets a `none` row, because a dead zone is coverage data too.
- **Map overlay:** one dot per probe, cyan-green for strong, yellow for marginal, red for weak, and a hollow red ring where nothing answered.
- **Live view:** stats, plus a per-repeater table with best/worst link and both directions.
- **Review:** loads any past run, or a Squatch range-test log from `/inw/range`, onto the map. Probing pauses while you review.
- **Background running:** it keeps the GPS and the main loop awake through the field-tool hooks, so it carries on with the screen off.
- **While driving:** a tone after each probe climbs with the link (a low blip when nothing answered), so you can hear coverage without looking. A repeater no run has seen before gets a fanfare and a toast; the ones seen are kept in `/rabbit/wardrive/known.txt`. Both can be turned off in the menu.
- **Export:** review a run, then export it to Google Earth (KML, coloured by link) or GeoJSON, in `/rabbit/wardrive/export`.

## Clock, time zone and holidays

**The time from the mesh.** The T-Deck has no clock chip. With no GPS fix, no internet and no phone app, MeshCore starts the clock at the newest contact change it has saved, which can be minutes or days behind. Every advert carries its sender's clock, though, so RabbitMesh keeps the latest time from each node it hears and, once at least three different nodes agree within 90 seconds, sets the clock to theirs (`src/meshclock_core.h`, with host tests; `src/meshclock.cpp`). One node with a wrong clock can't move it, it only ever moves the clock forward, and it stays out of the way while the GPS has a fix or WiFi is connected (they set the clock themselves).

**Time zone from location.** Settings > Clock & time > time zone > "set it from location (gps)", on by default. Once a minute it works out the zone (`src/tz_core.h`) from the GPS's fix, or, with none (indoors, or before the first fix), from the node's saved position (the last fix, or one set by hand or from the phone app), and switches the clock to it, daylight saving included. A fresh install starts on UTC until it has one or the other. It covers:
- **US:** the split states on their county lines, Arizona, Hawaii and Alaska.
- **Canada:** Saskatchewan without daylight saving, Newfoundland and the Maritimes.
- **Mexico:** its 2022 rules, including the border towns that keep US-aligned time.

It is tested on 111 real towns either side of the lines. Within a few km of a zone line it can pick the neighbour; picking a zone by hand turns it off so your choice sticks. Outside North America it leaves the zone alone. The date and time themselves come from the GPS, the phone or the mesh, as before.

**Holidays by date.** Each holiday's theme shows by itself while the holiday lasts, then the T-Deck goes back to the theme you chose (yours is never changed). Picking a theme in the menu during a holiday keeps yours until that holiday is over. "Holiday themes by date" in the theme menu turns it off. It goes by the local date, so the clock has to be set (GPS, phone or mesh). The dates (`src/holiday_core.h`, with host tests):

| Holiday | Shown |
|---|---|
| Halloween | Oct 15-31 |
| Thanksgiving (US) | the Friday before the 4th Thursday of November to the Sunday after |
| Christmas | Dec 1-26 |
| New Year's | Dec 31 - Jan 1 |
| Easter | the week before Easter Sunday (worked out each year) to Easter Monday |
| 4th of July | Jul 3-5 |

**Your birthday.** Save the month and day under **Settings → Display → My birthday**. The Theme menu edits the same value. Enter a date like `07-14`. Leave it empty to clear. When the local clock is valid and the date matches, the greeting appears automatically. Open the companion to see the cake and candles. On a holiday the greeting plays first, followed by the seasonal scene. The holiday theme switch is independent of your birthday. No name or birth year is stored. February 29 is celebrated on February 28 in other years.

## Messages: the outbox

A message that can't get through no longer just ends up FAILED. It waits in the **outbox** and goes out again by itself once the mesh is back:

- **A direct message** that wasn't delivered after all its tries waits until that contact, or any repeater, is heard again.
- **A channel post** that no repeater passed on within 30 seconds waits until a repeater is heard.

A waiting message shows **waiting** in amber under the bubble. It goes out with its original time, so anyone who already got it doesn't see it twice (a RabbitMesh T-Deck also recognises a late copy of a message it already has, even after a restart). Between two tries it waits at least a minute; after 5 more rounds, or 12 hours, it's marked FAILED. Up to 8 messages wait at once (a 9th makes the oldest give up), and they keep waiting across a restart when the clock is set.

While something waits, an **Outbox** row sits at the top of Messages. Open it, or select a waiting message in its chat, to **send now**, open the chat, or **stop sending it**. Settings > Messages > **resend when back in range** turns the outbox off; **outbox** there opens it too.
