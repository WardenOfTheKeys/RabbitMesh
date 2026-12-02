# RabbitMesh: notes for Claude Code

MeshCore firmware for the LilyGo T-Deck, built on Squatch Mesh (vendored, GPL-3.0). Shared with a local
mesh group, whose people install it from the GitHub releases. The point of the device is sending MeshCore
messages; everything else (Deck tools, wardriving, Watch) rides alongside and must never get in the way of that.
The owner likes many small releases: they show the project is active.

How to build, test, where things are and how releasing works: `docs/DEVELOPMENT.md`. Tool behaviour: `docs/TOOLS.md`.
What changed per version: `docs/releases/vX.Y.Z.md`.

## Rules

- **No secrets in the repo, ever.** No WiFi passwords, tokens, API keys, MAC addresses of real devices, or
  real internal IPs; use placeholders like `<NODE_IP>`. Keys a feature needs (a WiGLE key, a webhook token) are
  entered on the device or kept in the OS keychain, never committed.
- **The release signing key lives only in the GitHub secret `RABBITMESH_SIGNING_KEY`** (and with the owner).
  Never ask for it, print it, or write it to disk. `.gitignore` keeps `RABBITMESH_SIGNING_KEY*` and `*.sig` out.
- **Publish a release only when the owner says yes.** Building, committing and pushing to `main` are fine.
- **USB install must always keep working:** every release carries both the full bin and the update bin.
- **WiFi updates** install only signed releases from this repo's own GitHub releases, and only when the user
  presses install. RabbitMesh never updates from, or reports to, Squatch or WadaMesh (bug reporter off,
  WadaMesh tile proxy compiled out). Keep it that way.
- No personal details (names, emails) in requests the firmware makes. User-Agent: `RabbitMesh/<version> (LilyGo T-Deck)`.
- Credit borrowed work (README credits, file headers) and keep its licence.
- Don't label a device by a vendor prefix that everyday gear shares (Liteon laptops are not cameras; low-confidence
  Flock matches are ignored in Watch for this reason).
- Don't create pull requests unless asked. Don't put AI model names in commits, code or docs.
- In shell, no globbed `rm`; use `"${VAR:?}"` guards.

## Working

- Version: `RABBITMESH_VERSION` in `platformio.ini`. Bump patch for fixes, minor for big new features.
- Before committing: `pio run -e t-deck-rabbit` builds, `test/run.sh` passes. If a Deck screen changed,
  `preview/render.sh` and copy the changed PNGs from `preview/out/` into `docs/`.
- New logic goes in a `*_core.h` header with a host test in `test/` (see `watch_core.h`, `updcore.h`).
- Each release gets `docs/releases/vX.Y.Z.md`, written for users, not developers.
- Releasing: `docs/DEVELOPMENT.md` > Releasing. Run the Release workflow from the Actions tab (or
  `gh api -X POST repos/WardenOfTheKeys/RabbitMesh/actions/workflows/release.yml/dispatches -f ref=main -f 'inputs[tag]=vX.Y.Z'`);
  the tag must match `RABBITMESH_VERSION`. It builds, tests, signs and publishes. Check the release has
  the full bin, update bin, `.sig` and `SHA256SUMS.txt`.
- With the T-Deck on USB: `pio run -e t-deck-rabbit -t upload` (hold the trackball while powering on for
  download mode), and the serial log at 115200 baud (`help` lists RabbitMesh's serial commands).
- The ESP32-S3 has Bluetooth LE only, no Classic: nothing can hear Classic Bluetooth devices.

## State (keep this current)

- Latest release: v0.2.0 (Watch, skimmer check, Trip tile removed). Watch and the skimmer check are not
  yet tested on hardware.
- Ideas offered to the owner, none chosen yet:
  1. Outbox: a DM that failed after its retries resends when the contact or a repeater is heard again.
  2. Channel messages typed with no repeater in range wait and send when one is heard.
  3. Quick-send a canned message from the Deck.
  4. Wardrive: keep sightings made during GPS dropouts (a truck cab) and place them along the route once
     the fix returns.
  5. A "new networks" counter across all drives.
  6. WiGLE upload over WiFi (key entered on the device).
