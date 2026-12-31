# RabbitMesh

Mesh firmware for the **LilyGo T-Deck / T-Deck Plus** and the **Elecrow ThinkNode M9**, with a cyberpunk rabbit. A hooded rabbit with a radio faces you on the lock screen, blinks behind his visor and answers a poke, and a hub of radio and field tools called the **Deck** puts wardriving, surveillance spotting and signal hunting in your pocket. It runs on [MeshCore](https://github.com/meshcore-dev/MeshCore), so it talks to every other MeshCore device and the MeshCore phone app.

![Neon Rabbit lock screen](docs/rm-ui-lock.png)

- **Wardriving:** LoRa mesh coverage, and WiFi + Bluetooth to a WiGLE file, with one press (**Drive mode**).
- **Watch:** what's around you on WiFi and Bluetooth: Flock and other plate readers, police body cams and gunshot sensors; AirTags and other trackers, with a warning when one seems to be **following you**; hidden cameras, camera glasses and smart speakers (a room check); Flipper Zeros, Pwnagotchis and WiFi attacks; drones, with where their pilot is; and a **skimmer check** for the gas pump or ATM in front of you. Plus the map of ALPR cameras around you, with warnings as you approach.
- **Signal tools:** fox hunt (LoRa, WiFi or Bluetooth, with a "which way is stronger" arrow), spectrum analyzer, RF monitor and packet log.
- **Field tools:** MECP emergency messages, SOS, range test, nearby-contacts radar.
- **Themes:** Neon Rabbit, Red Team and Blue Team, and six seasonal scenes that follow the calendar.

Built on [Squatch Mesh](https://github.com/BamBam1121/inw-mesh), with tools that started from [WadaMesh](https://github.com/ALLFATHER-BV/wadamesh). See [Credits](#credits--license).

## What you need

- A **LilyGo T-Deck or T-Deck Plus**. The Plus has GPS built in; a plain T-Deck needs one added for the GPS tools.
- Or an **Elecrow ThinkNode M9**, GPS built in (see [ThinkNode M9](#thinknode-m9)).
- A **microSD card** for the logs (wardrive, WiGLE, tracks, camera map), formatted **FAT32** (see [The SD card](#the-sd-card)). Most tools still run without one.
- A computer with **Chrome or Edge** to flash it.

## Install

You need two files from the [latest release](../../releases/latest), or build them yourself ([docs/DEVELOPMENT.md](docs/DEVELOPMENT.md)). `tdeck` in the name means the file is for a T-Deck, `m9` for a ThinkNode M9. Never flash one device's file on the other. The table and steps below show the T-Deck; for the M9, use the `m9` files at the same addresses and see [ThinkNode M9](#thinknode-m9).

| File | Flash at | When |
|---|---|---|
| `rabbitmesh-<version>-tdeck-full.bin` | `0x0` | **First install**, coming from any other firmware. It replaces everything, settings included, so back up first. |
| `rabbitmesh-<version>-tdeck-update.bin` | `0x10000` | **Updating** RabbitMesh. Keeps your settings, contacts and identity. |

1. Put the T-Deck in download mode: **hold the trackball down** while you switch it on, then plug it in by USB.
2. Open the [Espressif web flasher](https://espressif.github.io/esptool-js/) in Chrome or Edge, set the baud rate to 921600, and press **Connect**.
3. Add the file at its address from the table and press **Program**. When it's done, switch the T-Deck off and on.

> **Updating: don't erase first.** Erasing wipes the bootloader, and the update file alone can't start the T-Deck. If that happens, flash the **full** file at `0x0` and it boots again.

From a terminal instead (`pip install esptool`):

```bash
esptool.py --chip esp32s3 write_flash 0x0 rabbitmesh-0.1.0-tdeck-full.bin       # first install
esptool.py --chip esp32s3 write_flash 0x10000 rabbitmesh-0.1.0-tdeck-update.bin # update
```

## First steps

1. **Pair the phone app (optional).** Each T-Deck picks its own Bluetooth PIN. Find it under **Settings > Bluetooth**.
2. **Save your WiFi network** under **Settings > WiFi**. It sets the clock, and lets the T-Deck download the camera map by itself.
3. **Get a GPS fix once**, outside. That sets the time zone; after that it works indoors too.
4. **Open the Deck** with `t` on the home screen. Select **All** on the T-Deck or press `L` on the M9 for the full grid of shortcuts.

![The Deck](docs/rm-ui-tools.png)
![All tools](docs/rm-ui-grid.png)

| Key | Tool | What it's for |
|---|---|---|
| `d` | **Drive** | one press starts the trip, mesh survey, WiFi + BT wardrive and camera warnings; a summary when you stop |
| `w` | **Wardrive** | mesh coverage: which repeaters hear you, and how well, on the map |
| `b` | **WiFi/BT** | WiFi networks and Bluetooth devices to a WiGLE CSV you can upload at wigle.net; "follow one" walks one down with the arrow |
| `f` | **Watch** | surveillance gear, trackers following you, room check, hacking tools and attacks, drones; the ALPR camera map and approach warnings |
| `x` | **Fox** | walk a signal down: any mesh signal, one repeater, one WiFi network or one Bluetooth device |
| `r` | **RF Monitor** | signal, noise, the latest packets; pick one to see who sent it; `l` logs every packet |
| `s` | **Spectrum** | a sweep of the band around your mesh channel (the mesh pauses while it sweeps) |
| `a` | **Airtime** | how busy the channel is |
| `n` | **Radar** | contacts with a position, around you |
| `e` | **MECP** | emergency codes: write them, and get alerted by MAYDAY/URGENT |
| `i` | **Field** | range test, SOS, breadcrumb trail |
| `c` | **SD card** | what's on the card; look at or delete files; formats a card the T-Deck can't read |
| `m` | **Motion** | WiFi sensing: learns your still room, then says when someone moves in it (needs your WiFi; a guess, not an alarm) |
| `g` | **Game** | Burrow Breaker: knock down the server wall with the rabbit's hoverboard (see below) |
| `o` | **More** | every other tool and setting |

| Drive | Watch | Fox hunt |
|---|---|---|
| ![Drive](docs/tool-drive.png) | ![Watch](docs/tool-watch.png) | ![Fox hunt](docs/tool-fox.png) |
| **Drive summary** | **Flock cameras** | **Skimmer check** |
| ![Drive summary](docs/tool-drive-summary.png) | ![Flock cameras](docs/tool-flock.png) | ![Skimmer check](docs/tool-skimmer.png) |
| **WiFi + BT wardrive** | **Mesh wardrive** | **Finds on the map** |
| ![WiFi + BT wardrive](docs/tool-wifibt.png) | ![Mesh wardrive](docs/tool-wardrive.png) | ![Finds on the map](docs/tool-map-finds.png) |

Each tool says what it's waiting for, such as `needs: gps fix ok, sd card NO`. The details of every tool are in **[docs/TOOLS.md](docs/TOOLS.md)**.

### Burrow Breaker

![Burrow Breaker on the two handhelds](docs/rm-ui-burrow.png)
Play **Burrow Breaker** from the Deck. Your rabbit pilots a hoverboard through eight boards, then the cycle speeds up. The game uses the active RabbitMesh theme. A solid metal panel needs two hits. Break several blocks between paddle contacts to build a bonus up to 5×. Catch carrots for a wider board (W), up to three balls (M), slow motion (S) or another life (+).

| Action | T-Deck | ThinkNode M9 |
| --- | --- | --- |
| Move | Roll left or right, drag, or use A and D | Left or Right |
| Aim before launch | Roll up or down | Up or Down |
| Play, launch or resume | Tap or click | Center |
| Pause | Click, tap the top-right pause icon or press P | Center or P |
| Toggle sound | S | S |
| Quit | Backspace | Back |

The high score and sound setting survive restarts. The mesh stays active. The game pauses when the display sleeps or when you return from another screen.

## ThinkNode M9

From v0.3.3 every release has the M9's own pair of files: `rabbitmesh-<version>-m9-full.bin` at `0x0` for the first install, `rabbitmesh-<version>-m9-update.bin` at `0x10000` to update. Plug it in by USB and pick its serial port (a CH340) in the web flasher. After that it can update over WiFi, like the T-Deck. It has the same app, mesh and Deck as the T-Deck, driven from the keypad:

- **Arrows** move (on the map they pan); **z / x** zoom the map.
- **Center** chooses, and unlocks the lock screen; so does any round key.
- **In a chat:** center on an empty box opens the emoji, and sends once you've typed. **Down** opens the emoji at any time. Up to a message, then center: reply, quote, send again.
- **Back** goes back; **Home** goes home, and locks from the home screen.
- **Round keys** jump straight there from anywhere: chat to the chats, map to the map, location to the GPS page, the list key to the Deck.
- No touchscreen: a letter or an arrow on the lock screen gets the rabbit talking.

This is the M9's first release. Screen, keys, sending, receiving, the phone app and a GPS fix work on a v1 board. Still being checked: battery %, the buzzer and power saving. The spectrum tool needs the T-Deck's radio and says so on the M9.

**Coming from the stock firmware:** the full file replaces it, contacts included. Your phone still remembers the old pairing, so the app connects but shows nothing: **forget the M9 in the phone's Bluetooth settings** (and remove it in the MeshCore app), then pair again with the PIN under Settings > Bluetooth.

## Themes

Neon Rabbit (a rainy neon city, the default), **Red Team** (a data centre after hours) and **Blue Team** (a security operations centre). The lock screen, companion and dashboard follow Halloween, Thanksgiving, Christmas, New Year's, Easter and the 4th of July. Your own theme comes back after. Turn it off under the theme menu's "holiday themes by date".

![holidays](docs/rm-ui-seasonal.png)

More about the character and how he's drawn: [docs/CHARACTER.md](docs/CHARACTER.md).

## Privacy: what it sends, and where

- **It never updates by itself, and never reports anything** to the projects it's built on. It installs a new version only when you press install, and only RabbitMesh's own, signed.
- **New versions:** once a week, while on WiFi, it asks this project's GitHub page for the newest version, and tells you if there's a newer one. Nothing about you or your device is sent. Turn it off under Settings > System.
- **WiGLE:** RabbitMesh only writes the file. It never contacts WiGLE; uploading is up to you.
- **The only internet addresses in the firmware:**
  - `data.dontgetflocked.com`: the camera map, when you update it (at most once a day);
  - `tile.openstreetmap.org`: map tiles while you look at the map;
  - `pool.ntp.org` and `time.google.com`: the clock;
  - `api.github.com`: the weekly new-version check above;
  - `github.com` (and GitHub's file store it sends downloads on to): a new version's files, only when you press install.
- **Watch** only listens. Nothing is ever transmitted at anything it finds.

## Staying up to date

RabbitMesh tracks [MeshCore](https://github.com/meshcore-dev/MeshCore): each MeshCore release gets a RabbitMesh build on it.

- **Each device fetches only its own update file** (a T-Deck the `tdeck` one, an M9 the `m9` one), so a WiFi update can't put the wrong firmware on.
- **Your T-Deck tells you** when a new version is out (once a week, on WiFi), and Settings > System > check for updates asks now.
- **Install it over WiFi** (from 0.1.4 on): Settings > System > **install vX.Y.Z over wifi**. It downloads about 3 MB from this project's GitHub, checks the file is signed with RabbitMesh's release key (anything else is thrown away), and restarts into it. Settings, contacts and identity stay. Keep it on WiFi and above 30% battery (or plugged in) while it runs; a minute or so. From 0.3.5 on, a download that breaks carries on from where it stopped.
- **If a new version won't start,** the T-Deck goes back to the one before by itself: the new one is on trial for its first 15 seconds.
- **Or by USB, as before:** flash the new **update** file at `0x10000` (see Install). That always works, whichever way it was last updated.
- **Or watch this repository:** Watch > Custom > Releases on GitHub emails you when there's a new one.

## The SD card

The T-Deck reads **FAT32** only. Cards of 32 GB and under usually come that way. Bigger cards (64 GB and up) come as **exFAT**, which the T-Deck can't read, so it acts as if there's no card. Any size works once it's FAT32.

- **Easiest: on the T-Deck.** Put the card in, open Deck > SD card (`c`). If the card can't be read, it offers **format it as FAT32**. That erases the card.
- **Windows:** File Explorer only offers FAT32 up to 32 GB. For a bigger card use a free tool such as [Rufus](https://rufus.ie) (Boot selection: Non bootable, File system: FAT32) or format it on the T-Deck.
- **Mac:** Disk Utility > View > Show All Devices, select the card itself (not the volume under it), Erase, Format: **MS-DOS (FAT)**, Scheme: **Master Boot Record**.
- **Linux:** `sudo mkfs.vfat -F 32 /dev/sdX1` (check the device name first).

Push the card in until it clicks. You can put it in with the T-Deck on; the SD card page looks again each time you open it.

## Troubleshooting

- **"No sd card" with a card in.** Open Deck > SD card. "Can't be read" means it isn't FAT32: format it there (or see [The SD card](#the-sd-card)). "No sd card found" means the slot doesn't see it: push it in until it clicks, or try another card.

- **The clock is wrong or shows UTC.** Get a GPS fix outside once, connect the phone app, or save a WiFi network. With none of those, it sets the clock from the mesh once three nearby nodes agree on the time.
- **"No camera map".** Watch > update camera map. It needs an SD card and a saved WiFi network; it turns the WiFi on and off by itself.
- **The Flock camera view says "Liteon radio - laptops use these too".** That's a laptop or similar, not a camera. Camera-grade hits are shown in red and sound an alarm.
- **Watch says a tracker "may be following you".** It was heard at several places far apart over several minutes while you moved. An AirTag or Find Hub tag only counts when it says it's away from its owner (yours, with you, doesn't). If it's yours anyway (a Tile, say): open it and tick **this one is mine**. **Walk it down** in the same page opens the fox hunt on it, to find where it's hidden.
- **A tool seems to do nothing.** Read its "needs:" line: usually a GPS fix, the SD card, or the WiFi setting.
- **It won't boot after flashing.** Flash the full file at `0x0` (see Install).

## Logs and debugging

When something isn't working, these show what the T-Deck saw, from quickest to most detailed:

1. **On the T-Deck:** Settings > System > **log**. The last 48 events, newest first: WiFi joins, what set the clock, update checks (a failed one says why: `upd tls ...` is the secure connection's own error, `upd ram ...` the memory there was), contact saves and more.
2. **Settings pages that report status:** Wi-Fi > map tiles shows `N ok, M failed (http X)` (X is the last error: below zero means no connection), Clock & time > **set by** says what set the clock, System > **newest** says how the last update check went.
3. **Over USB:** plug it into a computer and open a serial monitor at **115200 baud** (`pio device monitor -b 115200`, the Arduino IDE's Serial Monitor, PuTTY or `screen`). Every log line prints there as it happens, with more detail than fits on the screen. Type a command and press Enter:

   | Command | What it shows |
   |---|---|
   | `log` | the on-device log, newest first |
   | `ram` | free memory (internal and PSRAM) |
   | `batt` | the battery's readings |
   | `status` | firmware, radio and number of contacts |
   | `help` | this list |

Nothing leaves the T-Deck: RabbitMesh has no crash reporting or telemetry, so logs exist only on the device and over USB. Found a bug? [Open an issue](https://github.com/WardenOfTheKeys/rabbitmesh/issues) with what you did, what you expected, and a photo of the log.

## Building from source

`pip install platformio`, then `pio run -e t-deck-rabbit` in this folder. Everything it needs is in this repository. Everything else (the flash files, tests, previews, the code map and the MeshCore version) is in **[docs/DEVELOPMENT.md](docs/DEVELOPMENT.md)**.

## Credits & license

GPL-3.0, like both projects it's built from.

- [Squatch Mesh](https://squatchmesh.com) / [BamBam1121/inw-mesh](https://github.com/BamBam1121/inw-mesh): GPL-3.0. RabbitMesh is built on its T-Deck firmware (tag `tdeck-v1.2.7`), whose source is in this repository with RabbitMesh's changes; its own third-party notices are in `licenses/SQUATCH-THIRD_PARTY.md`
- [WadaMesh](https://wadamesh.com) / [ALLFATHER-BV/wadamesh](https://github.com/ALLFATHER-BV/wadamesh): GPL-3.0. Wardrive design, including the probe-not-listen approach, both-way links and the review mode, by the WadaMesh contributors (Wardrive 1.2 review by tmetz1987)
- [MECP](https://github.com/xiang-dev-1/MECP) by xiang-dev-1: the protocol is CC0; the English code table in `src/mecp_core.h` is CC BY 4.0
- [MeshCore](https://github.com/meshcore-dev/MeshCore)
- [SquachWatch-CYD](https://github.com/skizzophrenic/SquachWatch-CYD) by skizzophrenic, GPL-3.0: Watch's signatures and their confidence grades, the Remote ID decoder, and the deauth-flood and evil-twin rules (`src/watch_core.h`), with the registry corrections to the Flock list. It credits flock-you, nite-oui-collection, DeFlockJoplin, all-cameras-are-beacons, OUI-SPY, [nyanBOX](https://github.com/jbohack/nyanBOX) (the AirTag patterns) and the furiousMAC continuity research
- [flock-you](https://github.com/colonelpanichacks/flock-you) by colonelpanichacks, MIT (`licenses/flock-you-MIT.txt`): the Flock camera signatures and detection method in `src/flock_core.h`, built on research by @NitekryDPaul ([nite-oui-collection](https://github.com/nitekry/nite-oui-collection)) and DeFlockJoplin
- [DeFlock](https://deflock.org) and [deflock-data](https://github.com/flockhopper3/deflock-data) (MIT): the camera map's source; the cameras themselves are © [OpenStreetMap](https://www.openstreetmap.org/copyright) contributors, ODbL
- [M5PORKCHOP](https://github.com/0ct0sec/M5PORKCHOP) by 0ct0sec and its [CYD port](https://github.com/Xombi3/Porkchop-cyd-Port) by xom, MIT: the inspiration for the RabbitMesh game layer (XP, levels, badges, daily quests). RabbitMesh keeps only the passive, listen-only half; its attack modes are deliberately not ported
- [RuView](https://github.com/ruvnet/ruview) by ruvnet, MIT: the idea and method behind Motion (WiFi channel-state motion sensing: per-carrier amplitude spread against a learned still-room baseline), written afresh for the ESP32 in `src/motion_core.h`
- [Inter](https://github.com/rsms/inter) by The Inter Project Authors, SIL Open Font License 1.1 (`Tools-OFL.txt`): the lettering on the tool pages (`src/deck_type.h`)
- [miniz](https://github.com/richgel999/miniz), MIT (`licenses/miniz-MIT.txt`): the gzip inflate the host tests use (the T-Deck uses the copy in the ESP32-S3 ROM)
