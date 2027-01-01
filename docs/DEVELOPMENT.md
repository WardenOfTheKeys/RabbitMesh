# Building and working on RabbitMesh

For installing a ready-made build, see the [README](../README.md). This page is for building it yourself and for changing it.

## How the source is put together

RabbitMesh is built on [Squatch Mesh](https://github.com/BamBam1121/inw-mesh)'s T-Deck firmware (GPL-3.0), whose source is kept in this repository: everything needed builds from here alone. It was imported unmodified from Squatch's tag `tdeck-v1.2.7` (commit `cf32120`) in one commit ("Import Squatch Mesh's T-Deck firmware"), and RabbitMesh's changes to those files are in the commit after it, so `git diff <import commit> -- <file>` shows what RabbitMesh changed in any of them. RabbitMesh's own files sit beside them in `src/`. MeshCore and the other libraries come in through PlatformIO, pinned to exact versions in `platformio.ini`.

You need [PlatformIO](https://platformio.org) (`pip install platformio`) and git.

```bash
pio run -e t-deck-rabbit             # build, from the top of the repository
pio run -e t-deck-rabbit -t upload   # flash over USB: hold the trackball while powering on for download mode
```

Back up the T-Deck first (Settings > backup). The build uses about 91% of the app slot and 53% of RAM.

To change RabbitMesh, edit the files in `src/` (RabbitMesh's own and Squatch's alike) and build again.

**The two flash files.** After `pio run`:

```bash
B=.pio/build/t-deck-rabbit
esptool.py --chip esp32s3 merge_bin -o rabbitmesh-tdeck-full.bin --flash_mode dio --flash_freq 80m --flash_size 16MB \
  0x0 $B/bootloader.bin 0x8000 $B/partitions.bin \
  0xe000 ~/.platformio/packages/framework-arduinoespressif32/tools/partitions/boot_app0.bin 0x10000 $B/firmware.bin
cp $B/firmware.bin rabbitmesh-tdeck-update.bin
```

**Sharing it.** RabbitMesh is GPL-3.0, like Squatch Mesh and WadaMesh. Anyone you give a binary to has the right to its source, so post the binary together with a link to this repository at the commit (or release) you built it from.

## ThinkNode M9

`pio run -e thinknode-m9-rabbit` builds RabbitMesh for the Elecrow ThinkNode M9: the same app
on the M9's own hardware layer (`src/m9`) and its LR1110 radio (`variants/inw_m9`). Pins come
from MeshCore's and Meshtastic's M9 builds. It runs on a v1 M9, and is released from v0.3.3 on. The Release job builds it too: `m9` is in
`BOARDS` in `.github/workflows/release.yml` and the release carries `-m9-full.bin` and `-m9-update.bin`. Flash the full bin at 0x0 (it erases whatever was there). The USB port is a CH340
to UART0, so the log is on that serial port at 115200, not the S3's own USB.

Keys: arrows move (pan on the map, z/x zoom), the center button chooses and unlocks, back goes
back, Home goes home (on home it locks). The round keys jump from anywhere, the lock screen too:
chat to the chats, map to the map, location to the GPS page, the list key to the Deck. The keypad
is read every 25 ms: its interrupt line never rises on a v1 board.

The panel runs without DMA: on the M9 everything sent by DMA arrived byte-swapped (wrong
colours in screen changes), while the CPU path is right. The spectrum tool needs an SX1262 and
says so.

## Testing without a T-Deck

```bash
test/run.sh                  # host tests: every tool's logic (wardrive, deck, spectrum, MECP, fox, WiGLE,
                             # flock, watch signatures and following, holidays, time zone, mesh clock,
                             # camera map, the games, update checks and signatures), Meshtastic's packets and the time
                             # sharing, and two nodes running MeshCore's own code that message each other (every emoji)
preview/render.sh            # the lock scenes, the rabbit, the Deck screens and the game, through the real drawing code,
                             # to preview/out/*.png
preview/meshtools.sh         # the same for the mesh tools and the Meshtastic visit
preview/burrow.sh            # plays the Burrow's real screens on mock hardware, then draws them in every theme
preview/system.sh            # the lock screen, home, chats, people, settings and Drive in every theme, with checks
                             # of every button, tap area and selection (handheld_review.inc)
preview/check.sh             # the earlier walking rabbit's animation checks: the walk, the talk frames, a stress test under ASan/UBSan
```

On Windows, run these under WSL (`wsl bash test/run.sh`); its g++ matches CI, while the native MinGW
toolchain needs extra flags. The shell scripts are kept LF-only (`.gitattributes`) so WSL/Linux bash runs them.

## Where things are

```
platformio.ini                   the build: env t-deck-rabbit, the version, the MeshCore pin
src/                             the firmware: Squatch Mesh's files (with RabbitMesh's changes) and RabbitMesh's own
variants/inw_tdeck/              the T-Deck board definition (from Squatch Mesh)
tools/patch_meshcore.py          edits MeshCore's source at build time (from Squatch Mesh)
licenses/                        the third-party licences, Squatch Mesh's notices among them

src/deck.{h,cpp}                 the Deck hub, RF Monitor (+ packet detail and packet log), Airtime, Radar, Trip
src/deck_draw.h                  how the Deck's screens look (shared by the device and the preview)
src/drive.{h,cpp}                Drive mode: one press for a drive, and its summary
src/wardrive.{h,cpp}             the mesh coverage survey, its log, menus and map overlay
src/wifidrive.{h,cpp}            the WiFi + Bluetooth wardrive (WiGLE CSV)
src/flock.{h,cpp}                Watch's menu and listener (WiFi frames, Bluetooth), the Flock camera view and map
src/watch.{h,cpp}                Watch: what's been heard, following trackers, alerts, its log and screens
src/watch_core.h                 Watch's signatures, Remote ID, deauth floods, evil twins, following (from SquachWatch-CYD)
src/fox.{h,cpp}                  the fox hunt (any signal, a repeater, a WiFi network)
src/spectrum.{h,cpp}             the spectrum analyzer: borrowing the radio, the sweep, handing it back
src/mecp.{h,cpp}                 MECP emergency messages: write, inbox, alerts
src/sdview.{h,cpp}               the SD card viewer (and formatting a card it can't read)
src/bricks*.{h,cpp}              Burrow Breaker: the game (bricks_core.h), its look (bricks_draw.h), its art
                                 (bricks_art.*, made from art/game/burrow_breaker_concept.png by
                                 tools/make_game_art.py), the screen
src/burrow*.{h,cpp}              the Burrow: its front page and the games' screens (burrow_draw.h and burrow_scene.h draw them)
src/{snake,blocks,sudoku}_core.h the games' rules, with host tests
src/rain.{h,cpp}, rain_core.h    Mesh rain
src/ringtones.{h,cpp}, ring_core.h  ringtones: the maker, the list, RTTTL, who gets which
src/bunny.{h,cpp}, bunny_core.h  the Bunny signal
src/visit.{h,cpp}, visit_{core,aes,draw}.h  Meshtastic: a visit, or both meshes at once (the radio in `visitradio`, packets, drawing)
src/both_core.h                  both at once: when to look over and for how long, and the share each mesh gets
src/letters.h                    where an emoji starts and ends, for the cursor and backspace
src/emoji_data.h                 GENERATED: the emoji. Add more with tools/add_emoji.py
src/meshtools.{h,cpp}, meshtools_{core,model,draw,atlas}.h  Repeater watch, Roll call, Antenna test, Carrot hogs (rules, what the screens show, drawing, its packed art)
src/needs.h                      the "needs: gps fix ok, sd card NO" line
src/meshclock.{h,cpp}            the clock from the mesh
src/tzauto.{h,cpp}               the time zone from location
src/holiday.{h,cpp}              the holiday themes by date
src/ble_up.h                     waking the Bluetooth stack for a scan
src/updcheck.{h,cpp}             the weekly "a new version is out" notice

src/*_core.h                     each tool's logic with no hardware in it, host-tested in test/:
                                 deck, wardrive, wigle, flock, watch, alpr (camera map), fox, spectrum, mecp,
                                 holiday, tz (time zones), meshclock

src/rabbitmesh_face{,_draw}.h    the lock screen: the rabbit, his scene and the clock
src/rabbitmesh_ui.h              the shared look: home, lists, menus, settings tiles, pop-ups
src/rabbit.h                     the earlier walking rabbit (not in the firmware now; nor are the scenes and sprites below)
src/rabbit_talk.h                what he says
src/scene_rabbit.h               the rainy neon city
src/scene_cyber.h                the Red Team and Blue Team scenes
src/scene_holiday.h              the holiday scenes
src/boot_rabbit.h                the boot screen's mark
src/rabbit_sprite.{h,cpp}        GENERATED by tools/make_sprite.py from art/
src/holiday_sprite.{h,cpp}       GENERATED by tools/make_holiday_sprites.py from art/holiday/
src/costume_sprite.h             GENERATED by tools/make_costumes.py (the Halloween ghost)

art/                             the owner's drawings and the frames made from them
tools/                           the art converters, alpr_extract.py (a bigger camera map on a computer),
                                 bump_meshcore.py (move to the newest MeshCore)
.github/workflows/               release.yml (build + publish on a version tag), meshcore-update.yml (weekly)
docs/releases/                   each version's release notes
test/                            host tests
preview/                         the host renderer: the real drawing code over a small LovyanGFX stand-in
docs/                            these pages and their pictures
```

The generated sprite files are committed, so building doesn't need Python. To change the art, see [the character](CHARACTER.md). The game's look comes from one picture, `art/game/burrow_breaker_concept.png`: a 320 x 240 screen drawn larger. Change it and run `python3 tools/make_game_art.py` to regenerate `src/bricks_art.*` (it also writes `art/game/background.png`, the background with the moving parts taken out, to check).

## Releasing

1. Set the version: `RABBITMESH_VERSION` in `platformio.ini`.
2. Write the notes in `docs/releases/vX.Y.Z.md` (optional; without them GitHub writes a list of changes).
3. Tag and push (`git tag vX.Y.Z && git push origin vX.Y.Z`), or on GitHub: Actions > Release > Run workflow, with the version; that tags the newest `main` itself.

The **Release** job (`.github/workflows/release.yml`) checks the tag matches the version, runs the host tests, builds, makes two flash files for each board in its `BOARDS` list (`-tdeck-`; `-m9-` once added) and `SHA256SUMS.txt`, checks each update file is the board its name says (each firmware names only its own file: `RABBIT_ASSET`, `src/updcore.h`), signs the update files, and publishes the release. T-Decks on WiFi notice it within a week (`src/updcheck.cpp`) and can install it from Settings > System.

**The release key.** A T-Deck installs over WiFi only an update file signed with RabbitMesh's release key: `rabbitmesh-<v>-tdeck-update.bin.sig`, Ed25519 over the file's SHA-256, made by `tools/sign_release.py`, checked against the public key in `src/updcore.h`. The private key (32 bytes, as 64 hex digits) is the repository secret `RABBITMESH_SIGNING_KEY` (Settings > Secrets and variables > Actions); without it the job publishes the release unsigned, with a warning, and that release goes on by USB only. Keep a copy of the key somewhere safe: GitHub won't show a secret again. If it's lost or leaks, make a new pair, put the new public key in `src/updcore.h`, and the release with it has to be flashed by USB once (T-Decks only trust the key they were built with).

**How a WiFi update goes** (`src/updcheck.cpp`): the update file is written to the spare app slot as it downloads, hashed as it goes, and switched to only if the signature checks out. The new version starts on trial (the bootloader's rollback, kept pending by `verifyRollbackLater()`); after 15 seconds it marks itself good, and if it restarted before that the bootloader goes back to the old one. Once good, it copies itself into the first app slot and starts from there next time, so the USB update file at `0x10000` always replaces what runs. If that slot changed since the update (someone flashed it by USB), it starts that instead.

## Keeping MeshCore current

Every Monday the **MeshCore update check** job (`.github/workflows/meshcore-update.yml`) runs `tools/bump_meshcore.py`. When MeshCore has a newer companion release, it moves the pin on a branch `meshcore-vX.Y.Z`, builds, runs the tests, and opens a pull request. If the build or tests fail (MeshCore changed something RabbitMesh relies on), it opens an issue instead, with the branch to fix it on. Run it by hand from the Actions tab (Run workflow), or locally:

```bash
python3 tools/bump_meshcore.py            # which MeshCore, and is there a newer one
python3 tools/bump_meshcore.py --apply    # move the pin, then build and test
```

For the job to open pull requests, allow it once: Settings > Actions > General > Workflow permissions > "Allow GitHub Actions to create and approve pull requests". Without that it opens an issue pointing at the branch.

## MeshCore version

RabbitMesh builds on MeshCore companion **v1.18.0** (`81dbae5`), the latest release when this was written, pinned to that exact commit in `platformio.ini`. A pin means every build is the code that was tested, and MeshCore's own changes come in on purpose. To move to a newer release by hand: `python3 tools/bump_meshcore.py --apply` (or put its `companion-vX.Y.Z` commit in that line yourself), build, and fix whatever `tools/patch_meshcore.py` reports (it edits MeshCore's source by pattern and stops if a pattern has moved) and whatever `src/node.cpp` no longer compiles against. Then test on a T-Deck: messages both ways, the phone app pairing (each device picks its own Bluetooth PIN; Settings > Bluetooth shows it), and a reboot keeping contacts and settings. Going from 1.17.1 to 1.18.0 took three small API changes in `node.cpp` and moving the PIN default, which 1.18 took out of `MyMesh::begin()`.

## Its own name, and nothing phoning home

**Boot screen.** RabbitMesh's own mark: a rabbit's head with tall ears and a visor, signal arcs rippling out of its antenna while it starts, over "RABBIT / M E S H" and "hop on the mesh // v0.1.0" (`geoMark` in `src/boot_rabbit.h`, drawn in plain shapes). The sprite version (the rabbit holding up his radio, `RABBIT_BOOT_ART`) stays switched off: on the first T-Deck it drew garbled.

![boot mark](boot_mark.png)

**Its own name everywhere you see it.** The status bar's default name ("RABBIT"), the System page's version, Tools' firmware line, the name the phone app shows (`LilyGo T-Deck (RabbitMesh)`), the boot line on the USB console, the User-Agent of map-tile requests, and "rabbit talks" in the display settings. The upstream firmware's lines about its sasquatch and its home region never come up. The About page says it's built on Squatch Mesh and WadaMesh's tools, as the GPL asks of a modified version. **It never updates itself from, or reports to, the projects it builds on.** The upstream update code and its crash reporter aren't even compiled into RabbitMesh: no update or report address is in the firmware, and nothing that writes firmware is linked in (`ota.cpp` is a stub in RabbitMesh, and `bugreport.cpp` compiles to nothing). RabbitMesh is only ever updated by flashing it. WadaMesh's map-tile proxy isn't offered either: tiles come from OpenStreetMap, or from a server you set yourself. The only addresses in the firmware:
- `data.dontgetflocked.com`: the Flock camera map, when you press "update camera map";
- `tile.openstreetmap.org`: map tiles while you view the map;
- `pool.ntp.org` and `time.google.com`: the clock;
- `api.github.com`: once a week on WiFi, the newest RabbitMesh release's version number (`src/updcheck.cpp`; Settings > System turns it off). Nothing is downloaded or installed.

![boot screen](boot_screen.gif)

## Fork safety

The `t-deck-rabbit` build defines `RABBITMESH=1`, which:

- **turns off automatic updates.** Squatch's update site would install stock Squatch over this firmware.
- **turns off problem reports and the daily check-in** that go to squatchmesh.com.
- **makes Neon Rabbit the default theme.**
- **opens the Deck** from the home screen's Tools card, dock button and `t` key.

## Hurdles & fixes

- **Squatch and WadaMesh can't just be merged.** Squatch draws with LovyanGFX directly; WadaMesh is LVGL and tracks its own MeshCore fork. *Fix:* use Squatch as the base and port the wardrive *idea*. Squatch already had a zero-hop discover with both-way SNR (`InwNode::discover`) and a range test, so the survey sits on top of those.
- **A fork that updates itself back to stock.** Squatch auto-installs releases from its own site. *Fix:* `RABBITMESH` turns off `ota::supported()`/`ota::tick()` and the problem reports.
- **The range test and the wardrive share one discover.** *Fix:* each one refuses to start while the other runs.
- **WadaMesh's tools are mostly Lua apps** on an SDK Squatch doesn't have. *Fix:* rebuild the useful ones natively on Squatch's data: its packet log feeds Monitor and Airtime, its contact list feeds the radar, its GPS feeds the trip. The drawing code is a header of templates over the canvas, so the T-Deck keeps its anti-aliased shapes and the same code renders on a PC for previews.
- **Borrowing the radio without deafening the node.** MeshCore's radio wrapper keeps its own "I'm receiving" state that nothing outside can reset, so after a sweep it can believe it's listening while the chip sits idle on the wrong frequency. *Fix (from WadaMesh's notes):* on hand-back, recalibrate the image filter for the mesh frequency, re-apply the mesh settings, and call `startReceive()` explicitly. The sweep also arms receive with its interrupt masked, so a packet caught mid-sweep can't leave a stale "packet ready" flag.
- **A hidden overload.** MeshCore's `CustomSX1262` declares its own `startReceive()`, which in C++ hides RadioLib's masked version. *Fix:* call it qualified, `radio.SX1262::startReceive(…)`. A stub that hides the overload the same way checks this compiles.
- **RabbitMesh's themes are built-in ids 6-8, after the upstream ones,** so saved ids and backups keep their numbers. Only those three are offered; theme-maker custom themes aren't, and a saved one shows the Neon Rabbit.
