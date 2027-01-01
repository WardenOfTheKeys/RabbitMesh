# Credits

RabbitMesh stands on a lot of other people's work. Thank you, all of you.

RabbitMesh itself is [GPL-3.0](LICENSE), like the two projects it grew from. If you think something here is missing or wrong, please [open an issue](https://github.com/WardenOfTheKeys/RabbitMesh/issues): it will be put right.

**RabbitMesh is a hobby project.** It isn't made, endorsed or supported by MeshCore, Meshtastic, LilyGo, Elecrow, WiGLE, Flock Safety, Apple, Google or anyone else named here. Their names are trademarks of their owners and are used only to say what RabbitMesh works with or listens for. Meshtastic® is a registered trademark of Meshtastic LLC.

## Built on

| Project | By | Licence | What RabbitMesh has from it |
|---|---|---|---|
| [Squatch Mesh](https://squatchmesh.com) ([inw-mesh](https://github.com/BamBam1121/inw-mesh)) | BamBam1121 | GPL-3.0 | the firmware RabbitMesh grew from (T-Deck `tdeck-v1.2.7`): its source is in this repository, with RabbitMesh's changes. Its own notices: [SQUATCH-THIRD_PARTY.md](licenses/SQUATCH-THIRD_PARTY.md) |
| [WadaMesh](https://www.wadamesh.com) ([source](https://github.com/ALLFATHER-BV/wadamesh)) | ALLFATHER-BV and contributors | GPL-3.0 | the wardrive's design (probing, both-way links, the review; Wardrive 1.2 review by tmetz1987), the spectrum analyzer, RF monitor, airtime, radar and trip, and what it learned about the T-Deck's hardware |
| [MeshCore](https://github.com/meshcore-dev/MeshCore) | Scott Powell / rippleradios.com and contributors | MIT | the mesh itself |

## Tools, signatures and data

| Project | By | Licence | What RabbitMesh has from it |
|---|---|---|---|
| [SquachWatch-CYD](https://github.com/skizzophrenic/SquachWatch-CYD) | skizzophrenic | GPL-3.0 | Watch's signatures and how sure they are, the drone Remote ID decoder, the deauth-flood and evil-twin rules (`src/watch_core.h`). It credits flock-you, nite-oui-collection, DeFlockJoplin, all-cameras-are-beacons, OUI-SPY, [nyanBOX](https://github.com/jbohack/nyanBOX) by jbohack (MIT, the AirTag patterns) and the furiousMAC continuity research |
| [flock-you](https://github.com/colonelpanichacks/flock-you) | colonelpanichacks | MIT ([text](licenses/flock-you-MIT.txt)) | the Flock camera signatures and method (`src/flock_core.h`), from research by @NitekryDPaul ([nite-oui-collection](https://github.com/nitekry/nite-oui-collection), MIT) and DeFlockJoplin |
| [flock-ble-detector](https://github.com/hackingbutlegal/flock-ble-detector) | hackingbutlegal | MIT | that a Flock battery's serial number is in what it sends (`flockSerial` in `src/watch_core.h`); no code copied |
| [AirGuard](https://github.com/seemoo-lab/AirGuard) | SEEMOO Lab, TU Darmstadt | Apache-2.0 | the rules for telling a tag from a phone, and whether it's away from its owner (`src/watch_core.h`); no code copied |
| [opendroneid-core-c](https://github.com/opendroneid/opendroneid-core-c) | Open Drone ID / Intel | Apache-2.0 | the reference for the drone Remote ID messages (`src/watch_core.h`); it made the sample frames in `test/rid_frames.h`; no code copied |
| [Kismet](https://github.com/kismetwireless/kismet) | Mike Kershaw (dragorn) and contributors | GPL-2.0 or later | the layout of DJI's own WiFi drone ID (`djiDroneId` in `src/watch_core.h`); no code copied |
| [DeFlock](https://deflock.org) and [deflock-data](https://github.com/flockhopper3/deflock-data) | the DeFlock community | MIT | the camera map's source |
| [OpenStreetMap](https://www.openstreetmap.org/copyright) | © OpenStreetMap contributors | ODbL (data), CC BY-SA 2.0 (map pictures) | the map, and the cameras on it |
| [MECP](https://github.com/xiang-dev-1/MECP) | xiang-dev-1 | CC0 (protocol), CC BY 4.0 (code table) | the emergency codes in `src/mecp_core.h`; 108 of its English entries, one of them (R03) reworded |
| [Meshtastic](https://meshtastic.org) | Meshtastic LLC and contributors | GPL-3.0 (their firmware) | nothing copied: the packets in `src/visit_core.h` were written from its published [protocol description](https://meshtastic.org/docs/overview/mesh-algo), and the tests compare them with packets made by its Python library |
| [RuView](https://github.com/ruvnet/ruview) | ruvnet | MIT | the idea and method behind Motion, written afresh in `src/motion_core.h` |

## Pictures, letters and sounds

- **The rabbit, his themes and scenes, and the game art:** supplied by RabbitMesh's owner.
- **Emoji:** [Noto Color Emoji](https://github.com/googlefonts/noto-emoji) by Google (SIL Open Font License 1.1), made small for the screen. The first 272 were converted by WadaMesh, the rest with `tools/add_emoji.py`.
- **Lettering:** [Inter](https://github.com/rsms/inter) by The Inter Project Authors (SIL Open Font License 1.1, [text](Tools-OFL.txt)), and the fonts that come with LovyanGFX.
- **Ringtones:** the six built in were written for RabbitMesh. RTTTL is the text format old Nokia phones made popular.

## Libraries inside the firmware

Their full licence texts are in [licenses/LIBRARIES.txt](licenses/LIBRARIES.txt), which also comes with every release.

| Library | By | Licence | For |
|---|---|---|---|
| [RadioLib](https://github.com/jgromes/RadioLib) | Jan Gromeš | MIT | the LoRa radios |
| [LovyanGFX](https://github.com/lovyan03/LovyanGFX) | lovyan03, with work by Adafruit and Bodmer | FreeBSD, BSD and MIT | the screen |
| [Crypto](https://github.com/rweather/arduinolibs) | Rhys Weatherley, Southern Storm Software | MIT | encryption |
| [ed25519](https://github.com/orlp/ed25519) | Orson Peters | zlib | signatures |
| [ArduinoJson](https://github.com/bblanchon/ArduinoJson) | Benoît Blanchon | MIT | settings files |
| [CayenneLPP](https://github.com/ElectronicCats/CayenneLPP) | Electronic Cats | MIT | telemetry |
| [RTClib](https://github.com/adafruit/RTClib), [BusIO](https://github.com/adafruit/Adafruit_BusIO) | Adafruit Industries | MIT | the clock chip |
| [Melopero RV3028](https://github.com/melopero/Melopero_RV-3028_Arduino_Library) | Melopero | MIT | the clock chip |
| [base64](https://github.com/Densaugeo/base64_arduino) | Densaugeo | MIT | channel keys |
| [Arduino core for ESP32](https://github.com/espressif/arduino-esp32), [ESP-IDF](https://github.com/espressif/esp-idf) | Espressif | LGPL-2.1, Apache-2.0 | the chip |

Only for building, testing and installing: [PlatformIO](https://platformio.org), [miniz](https://github.com/richgel999/miniz) (MIT, [text](licenses/miniz-MIT.txt)), and Espressif's [web flasher](https://github.com/espressif/esptool-js) (Apache-2.0). Squatch Mesh's source for another device, the T-LoRa Pager, can use an NFC library under [ST's own licence](licenses/ST-SLA0052.txt); it isn't in RabbitMesh's firmware.

## Ideas

No code or art was taken from these, but they gave RabbitMesh ideas:

- [M5PORKCHOP](https://github.com/0ct0sec/M5PORKCHOP) by 0ct0sec (MIT) and its [CYD port](https://github.com/Xombi3/Porkchop-cyd-Port) by xom: levels, badges and daily quests. RabbitMesh has only the listening half; the attack modes were deliberately left out.
- [Saitama](https://github.com/868meshbot/Saitama) by 868meshbot: names raining down the screen, and games on a mesh device.
- [Faro](https://github.com/radek-sixi/sixi-tdeck-plus) by radek-sixi: more games.
- [MeshCoreTerm](https://github.com/dabeani/meshcoreterm) by dabeani: a friend setting off your siren.
- [awesome-meshcore](https://github.com/samuk/awesome-meshcore) by samuk and contributors: the list that led to all three.
