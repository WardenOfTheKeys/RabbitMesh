# Contributing to RabbitMesh

RabbitMesh is MeshCore firmware for the LilyGo T-Deck, built on Squatch Mesh (vendored, GPL-3.0) and
used by a local mesh group who install it from the GitHub releases. The point of the device is sending
MeshCore messages; everything else (the Deck tools, wardriving, Watch) rides alongside and must never get
in the way of that. Small, frequent releases are welcome.

How to build, test and release, and where things are: [docs/DEVELOPMENT.md](docs/DEVELOPMENT.md). What
each tool does: [docs/TOOLS.md](docs/TOOLS.md). What changed in each version: `docs/releases/`.

## Before you start

Pull first (`git pull`): changes land on `main` from more than one machine.

## Rules

- **No secrets in the repo, ever.** No WiFi passwords, tokens, API keys, MAC addresses of real devices,
  or real internal IPs; use placeholders like `<NODE_IP>`. A key a feature needs (a WiGLE key, a webhook
  token) is entered on the device or kept in the OS keychain, never committed.
- **The release signing key lives only in the GitHub secret `RABBITMESH_SIGNING_KEY`.** Never ask for it,
  print it or write it to disk. `.gitignore` keeps `RABBITMESH_SIGNING_KEY*` and `*.sig` out.
- **Releases are published only when the maintainer says so.** Building, committing and pushing to `main`
  are fine.
- **USB install must keep working:** every release carries both the full bin and the update bin.
- **WiFi updates** install only signed releases from this repository's own releases, and only when the
  user presses install. RabbitMesh never updates from, or reports to, Squatch or WadaMesh (the bug
  reporter is off, the WadaMesh tile proxy is compiled out).
- No personal details in requests the firmware makes. User-Agent: `RabbitMesh/<version> (LilyGo T-Deck)`.
- Credit borrowed work (README credits, file headers) and keep its licence.
- Don't label a device by a maker prefix that everyday gear shares (Liteon laptops are not cameras).
- Commit messages describe the change; no tool or assistant attribution lines.
- In shell scripts, no globbed `rm`; guard variables with `"${VAR:?}"`.

## How changes are made

- Version: `RABBITMESH_VERSION` in `platformio.ini`. Patch for fixes, minor for big new features.
- Before committing: `pio run -e t-deck-rabbit` builds and `test/run.sh` passes (on Windows, run it in
  WSL). If a Deck screen changed, run `preview/render.sh` and copy the changed PNGs from `preview/out/`
  into `docs/`.
- After changing menu text, `tools/check_text_fit.py` lists any row too long for the 320 px screen.
- New logic goes in a `*_core.h` header with a host test in `test/` (see `watch_core.h`, `updcore.h`).
- Each release gets `docs/releases/vX.Y.Z.md`, written for the people using it.
- Releasing: run the Release workflow from the Actions tab with the tag (`vX.Y.Z`, matching
  `RABBITMESH_VERSION`). It builds, tests, signs and publishes. Check the release has the full bin, the
  update bin, its `.sig` and `SHA256SUMS.txt`.
- With a T-Deck on USB: `pio run -e t-deck-rabbit -t upload` (hold the trackball while powering on for
  download mode); serial log at 115200 baud, `help` lists the serial commands.
- Flash use is about 85% of the app slot: check the size before adding anything large.
- The ESP32-S3 has Bluetooth LE only, no Classic.

## Open ideas

1. Outbox: a DM that failed after its retries resends when the contact or a repeater is heard again.
2. Channel messages typed with no repeater in range wait and send when one is heard.
3. Quick-send a canned message from the Deck.
4. Wardrive: keep sightings made during GPS dropouts (a truck cab) and place them along the route once
   the fix returns.
5. A "new networks" counter across all drives.
6. WiGLE upload over WiFi (key entered on the device).
7. Test Watch and the skimmer check on hardware.
