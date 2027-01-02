# Help

Installing is in the [README](../README.md#install). What each tool does is in [TOOLS.md](TOOLS.md).

- [Troubleshooting](#troubleshooting)
- [ThinkNode M9](#thinknode-m9): its keys, and coming from the stock firmware
- [The SD card](#the-sd-card)
- [Staying up to date](#staying-up-to-date)
- [Logs and debugging](#logs-and-debugging)

## Troubleshooting

- **"No sd card" with a card in.** Open Deck > SD card. "Can't be read" means it isn't FAT32: format it there (or see [The SD card](#the-sd-card)). "No sd card found" means the slot doesn't see it: push it in until it clicks, or try another card.
- **The clock is wrong or shows UTC.** Get a GPS fix outside once, connect the phone app, or save a WiFi network. With none of those, it sets the clock from the mesh once three nearby nodes agree on the time.
- **"No camera map".** Watch > update camera map. It needs an SD card and a saved WiFi network; it turns the WiFi on and off by itself.
- **The Flock camera view says "Liteon radio, as in laptops".** That's a laptop or similar, not a camera. Only the camera's own signature, or Flock's own radio, is shown in red and sounds an alarm; amber is a *possible* one.
- **The fox hunt says "turn wifi off".** The camera or drone you're following isn't a network, so the device has to listen for it, and it can't while it's on your WiFi.
- **No drone shows, but I can see one.** Small drones needn't send Remote ID, and some send it in a way this device can't hear. Turn Watch's *listen* on: it hears more than the wardrive does.
- **I updated, but where are the new things?** Most sit inside a tool. Settings > System > **what's new in this version** (or Deck > More) opens each one. *What is it?* and *heard here before* are on a camera's or sound sensor's own page, so one has to be heard first.
- **The skimmer check says "Nothing heard".** That's all it means. Many skimmers use a radio this device can't hear, or none: still give the reader a tug.
- **The list of trackers is shorter than it used to be.** Phones, Macs and AirPods send the same kind of message as an AirTag and were once counted as tags. Now only tags are.
- **Watch says a tracker "may be following you".** It was heard at several places far apart over several minutes while you moved. An AirTag, Find My, SmartTag or Find Hub tag only counts when it says it's away from its owner (yours, with you, doesn't). If it's yours anyway (a Tile, say): open it and tick **this one is mine**. **Walk it down** in the same page opens the fox hunt on it, to find where it's hidden.
- **A tool seems to do nothing.** Read its "needs:" line: usually a GPS fix, the SD card, or the WiFi setting.
- **It won't boot after flashing.** Flash the full file at `0x0` (see [Install](../README.md#install)).
- **Meshtastic says "Paused".** A tool that needs the radio is open or running. It goes on by itself when you leave it.
- **Nothing from Meshtastic.** The region and the channel speed have to match your neighbours': Meshtastic > Options. Radios there can be quiet for a long time.
- **"Download interrupted" when updating over WiFi.** Try again close to the router, or flash the update file by USB. From v0.3.5 on, a broken download carries on from where it stopped.

## ThinkNode M9

It has the same app, mesh and Deck as the T-Deck, driven from the keypad:

- **Arrows** move (on the map they pan); **z / x** zoom the map.
- **Center** chooses, and unlocks the lock screen; so does any round key.
- **In a chat:** center on an empty box opens the emoji, and sends once you've typed. **Down** opens the emoji at any time. Up to a message, then center: reply, quote, send again.
- **`q`** on the home screen or in Settings opens Quick settings.
- **Back** goes back; **Home** goes home, and locks from the home screen.
- **Round keys** jump straight there from anywhere: chat to the chats, map to the map, location to the GPS page, the list key to the Deck.
- No touchscreen: a letter or an arrow on the lock screen gets the rabbit talking.

The spectrum tool needs the T-Deck's radio and says so on the M9.

**Coming from the stock firmware:** the full file replaces it, contacts included. Your phone still remembers the old pairing, so the app connects but shows nothing: **forget the M9 in the phone's Bluetooth settings** (and remove it in the MeshCore app), then pair again with the PIN under Settings > Bluetooth.

## The SD card

Both devices read **FAT32** only. Cards of 32 GB and under usually come that way. Bigger cards (64 GB and up) come as **exFAT**, which they can't read, so the device acts as if there's no card. Any size works once it's FAT32.

- **Easiest: on the device.** Put the card in, open Deck > SD card (`c`). If the card can't be read, it offers **format it as FAT32**. That erases the card.
- **Windows:** File Explorer only offers FAT32 up to 32 GB. For a bigger card use a free tool such as [Rufus](https://rufus.ie) (Boot selection: Non bootable, File system: FAT32) or format it on the device.
- **Mac:** Disk Utility > View > Show All Devices, select the card itself (not the volume under it), Erase, Format: **MS-DOS (FAT)**, Scheme: **Master Boot Record**.
- **Linux:** `sudo mkfs.vfat -F 32 /dev/sdX1` (check the device name first).

Push the card in until it clicks. You can put it in with the device on; the SD card page looks again each time you open it.

## Staying up to date

RabbitMesh tracks [MeshCore](https://github.com/meshcore-dev/MeshCore): each MeshCore release gets a RabbitMesh build on it.

- **Each device fetches only its own update file** (a T-Deck the `tdeck` one, an M9 the `m9` one), so a WiFi update can't put the wrong firmware on.
- **Your device tells you** when a new version is out (once a week, on WiFi), and Settings > System > check for updates asks now.
- **Install it over WiFi** (from 0.1.4 on): Settings > System > **install vX.Y.Z over wifi**. It downloads about 3 MB from this project's GitHub, checks the file is signed with RabbitMesh's release key (anything else is thrown away), and restarts into it. Settings, contacts and identity stay. Keep it on WiFi and above 30% battery (or plugged in) while it runs; a minute or so. From 0.3.5 on, a download that breaks carries on from where it stopped.
- **If a new version won't start,** the device goes back to the one before by itself: the new one is on trial for its first 15 seconds.
- **Or by USB, as before:** flash the new **update** file at `0x10000` (see [Install](../README.md#install)). That always works, whichever way it was last updated.
- **Or watch this repository:** Watch > Custom > Releases on GitHub emails you when there's a new one.

## Logs and debugging

When something isn't working, these show what the device saw, from quickest to most detailed:

1. **On the device:** Settings > System > **log**. The last 48 events, newest first: WiFi joins, what set the clock, update checks (a failed one says why: `upd tls ...` is the secure connection's own error, `upd ram ...` the memory there was), contact saves and more.
2. **Settings pages that report status:** Wi-Fi > map tiles shows `N ok, M failed (http X)` (X is the last error: below zero means no connection), Clock & time > **set by** says what set the clock, System > **newest** says how the last update check went.
3. **Over USB:** plug it into a computer and open a serial monitor at **115200 baud** (`pio device monitor -b 115200`, the Arduino IDE's Serial Monitor, PuTTY or `screen`). Every log line prints there as it happens, with more detail than fits on the screen. Type a command and press Enter:

   | Command | What it shows |
   |---|---|
   | `log` | the on-device log, newest first |
   | `ram` | free memory (internal and PSRAM) |
   | `batt` | the battery's readings |
   | `status` | firmware, radio and number of contacts |
   | `help` | this list |

Nothing leaves the device: RabbitMesh has no crash reporting or telemetry, so logs exist only on the device and over USB. Found a bug? [Open an issue](https://github.com/WardenOfTheKeys/rabbitmesh/issues) with what you did, what you expected, and a photo of the log.
