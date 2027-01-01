# RabbitMesh

**Just-for-fun [MeshCore](https://github.com/meshcore-dev/MeshCore) firmware with a cyberpunk rabbit**, for the **LilyGo T-Deck / T-Deck Plus** and the **Elecrow ThinkNode M9**.

Send messages without cell service, see who's out there, hunt signals, map your mesh, and play a few games while you wait for an answer. It talks to every other MeshCore device and to the MeshCore phone app.

**[Download](../../releases/latest)** · [Install](#install) · [First steps](#first-steps) · [Every tool](docs/TOOLS.md) · [Help](docs/HELP.md) · [Credits](CREDITS.md)

| | | |
|---|---|---|
| ![Lock screen](docs/rm-ui-lock.png) | ![Home](docs/rm-ui-home.png) | ![Chat](docs/chat.png) |
| ![The Deck](docs/rm-ui-tools.png) | ![Meshtastic](docs/meshtastic.png) | ![The Burrow](docs/burrow.png) |

> It's a hobby project. It works, it's tested, and it's fun, but don't make it the only way you can call for help.

## What it does

- **Messages:** people, channels and rooms, with 430 emoji, quick replies, and a waiting list that tries again when somebody is back in range.
- **Meshtastic too:** listen to the public Meshtastic channel next to MeshCore, and write to it. [How that works with one radio](docs/TOOLS.md#meshtastic).
- **Wardriving:** where your mesh reaches, and WiFi and Bluetooth in a file for WiGLE, all with one press.
- **Watch:** trackers that seem to follow you, plate-reader cameras, hidden cameras, drones, card skimmers. It only listens.
- **Signal tools:** fox hunt, spectrum analyzer, radio monitor, antenna test, repeater watch.
- **Out and about:** range test, trail back to the start, roll call, SOS and emergency codes.
- **The Burrow:** four games, names of the mesh raining down, and a ringtone maker.
- **Nine themes**, six of them following the holidays.

## Install

You need a **computer with Chrome or Edge** and a **USB cable that carries data**. A microSD card (FAT32) is optional: the logs and maps go on it.

**1. Download one file** from the [latest release](../../releases/latest). Never put one device's file on the other.

| | First time | Updating RabbitMesh |
|---|---|---|
| **T-Deck, T-Deck Plus** | `rabbitmesh-…-tdeck-full.bin` | `rabbitmesh-…-tdeck-update.bin` |
| **ThinkNode M9** | `rabbitmesh-…-m9-full.bin` | `rabbitmesh-…-m9-update.bin` |
| **Address** | **`0x0`** | **`0x10000`** |
| **Your settings and contacts** | replaced: back up first | kept |

**2. Connect it.** T-Deck: hold the trackball down while you switch it on, then plug it in. M9: just plug it in.

**3. Flash it.** Open the [Espressif web flasher](https://espressif.github.io/esptool-js/), set the baud rate to 921600, press **Connect** and pick the device (the M9 shows up as a CH340). Put in the address from the table, choose the file, press **Program**. When it's done, switch the device off and on.

> **Updating? Don't erase first.** If you did and it won't start, flash the **full** file at `0x0`.

**After that, over WiFi:** Settings > System > **check for updates**, then **install over wifi**. It only ever installs when you press the button, and only files signed by RabbitMesh.

<details><summary>From a terminal</summary>

```bash
pip install esptool
esptool.py --chip esp32s3 write_flash 0x0     rabbitmesh-<version>-tdeck-full.bin     # first time
esptool.py --chip esp32s3 write_flash 0x10000 rabbitmesh-<version>-tdeck-update.bin   # update
```
</details>

## First steps

1. **Region and name:** check that Settings > Radio & Mesh matches your local mesh, and give yourself a name.
2. **Phone app (optional):** the Bluetooth PIN is under Settings > Bluetooth.
3. **WiFi:** save your network under Settings > WiFi. It sets the clock and fetches maps.
4. **GPS:** go outside once for a fix. That sets the time zone too. (A plain T-Deck has no GPS built in.)
5. **Open the Deck:** the **Deck** button on the home screen, `t` on the keyboard, or the list key on the M9.

**Emoji:** in a chat, click the trackball on the T-Deck, or press Center (or Down) on the M9.

## The tools

Press the letter in the Deck. [TOOLS.md](docs/TOOLS.md) explains each one.

| Key | Tool | What it's for |
|---|---|---|
| `d` | **Drive** | one press starts the trip, the mesh survey, WiFi + Bluetooth and camera warnings |
| `w` | **Wardrive** | which repeaters hear you, and how well, on the map |
| `b` | **WiFi/BT** | networks and devices around you, to a WiGLE file |
| `f` | **Watch** | trackers, cameras, skimmers, drones, WiFi attacks |
| `x` | **Fox** | walk a signal down |
| `r` | **RF Monitor** | signal, noise and the latest packets |
| `s` | **Spectrum** | a sweep of the band (T-Deck only) |
| `a` | **Airtime** | how busy the channel is, and who used it |
| `n` | **Radar** | contacts around you |
| `e` | **MECP** | emergency codes |
| `i` | **Field** | range test, SOS, trail, antenna test, repeater watch, roll call, Meshtastic |
| `c` | **SD card** | what's on it; formats a card it can't read |
| `m` | **Motion** | is somebody moving in the room? (a guess, not an alarm) |
| `g` | **Burrow** | games, Mesh rain, ringtones, Bunny signal |
| `o` | **More** | everything else |

| Drive | Watch | Fox hunt |
|---|---|---|
| ![Drive](docs/tool-drive.png) | ![Watch](docs/tool-watch.png) | ![Fox hunt](docs/tool-fox.png) |
| **Wardrive** | **Flock cameras** | **Skimmer check** |
| ![Wardrive](docs/tool-wardrive.png) | ![Flock cameras](docs/tool-flock.png) | ![Skimmer check](docs/tool-skimmer.png) |

**The mesh tools:** antenna test, repeater watch, roll call and carrot hogs.

![Mesh tools](docs/mesh-tools.png)

**The Burrow:** Burrow Breaker, Carrot Snake, Burrow Blocks, Burrow Sudoku, Mesh rain and the ringtone maker.

![The Burrow's games](docs/rm-ui-burrow.png)

**The themes:** Neon Rabbit, Red Team, Blue Team, and Halloween, Thanksgiving, Christmas, New Year's, Easter and the 4th of July.

![Themes](docs/rm-ui-seasonal.png)

## Privacy

- **It reports nothing to anybody.** No accounts, no tracking, no crash reports.
- **Watch only listens.** Nothing is sent at what it finds, and there are no attack tools. The WiFi wardrive looks for networks the way any phone does.
- **WiGLE:** it writes the file. Uploading it is up to you.
- **The only internet addresses in the firmware:**
  - `data.dontgetflocked.com`: the camera map, at most once a day;
  - `tile.openstreetmap.org`: the map while you look at it;
  - `pool.ntp.org` and `time.google.com`: the clock;
  - `api.github.com` and `github.com`: once a week, is there a new version (Settings > System turns it off), and its files when you press install.

## Something wrong?

[Help](docs/HELP.md) has the common problems, the SD card, the M9's keys and the logs. Still stuck, or found a bug? [Open an issue](https://github.com/WardenOfTheKeys/RabbitMesh/issues) with what you did and what you expected.

## Building it yourself

```bash
pip install platformio
pio run -e t-deck-rabbit          # or thinknode-m9-rabbit
```

[docs/DEVELOPMENT.md](docs/DEVELOPMENT.md) has the rest: tests, previews on a computer, and where things are. [CONTRIBUTING.md](CONTRIBUTING.md) has the rules.

## Credits and licence

[GPL-3.0](LICENSE). RabbitMesh is built on **[Squatch Mesh](https://github.com/BamBam1121/inw-mesh)** by BamBam1121, with tools that started from **[WadaMesh](https://github.com/ALLFATHER-BV/wadamesh)** by ALLFATHER-BV, and runs on **[MeshCore](https://github.com/meshcore-dev/MeshCore)**. Watch comes from **[SquachWatch](https://github.com/skizzophrenic/SquachWatch-CYD)** by skizzophrenic and **[flock-you](https://github.com/colonelpanichacks/flock-you)** by colonelpanichacks. Maps © [OpenStreetMap](https://www.openstreetmap.org/copyright) contributors.

**Everyone else, and every licence: [CREDITS.md](CREDITS.md).** Not made or endorsed by MeshCore, Meshtastic, LilyGo or Elecrow.
