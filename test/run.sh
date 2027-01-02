#!/usr/bin/env bash
# Host tests for the wardrive, deck, spectrum, MECP, fox hunt, WiGLE, Flock signature, holiday, time zone, mesh clock, game, update, Watch, Bluetooth maker, outbox, WiFi motion and camera-map, arcade and ringtone logic (no hardware, no PlatformIO).
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
OUT=$(mktemp -d)
for t in wardrive_core_test deck_core_test spectrum_core_test mecp_core_test fox_core_test wigle_core_test flock_core_test holiday_core_test tz_core_test meshclock_core_test bricks_core_test updcore_test updcore_m9_test updfetch_test watch_core_test watch_truth_test drive_core_test btmaker_core_test outbox_core_test roomsync_core_test motion_core_test finds_core_test xp_core_test games_core_test ring_core_test rain_core_test meshtools_core_test visit_core_test both_core_test spots_core_test; do
  g++ -std=c++17 -Wall -Wextra -Wno-unused-function -I"$HERE/../src" "$HERE/$t.cpp" -o "$OUT/$t"
  "$OUT/$t"
done
# The Warren companion's shows: holidays, birthdays, replay and the clock rolling over.
g++ -std=c++17 -Wall -Wextra -I"$HERE/../src" "$HERE/../preview/test_warren_shows.cpp" -o "$OUT/warren_shows_test"
"$OUT/warren_shows_test"
python3 "$HERE/center_key.py"
# Watch, the heard-before book and the fox hunt: the real files against a pretend radio, GPS and card.
bash "$HERE/finds.sh" "$OUT"
# The tools' front page and live pages: touch areas, long names, nothing over the status bar.
for b in tdeck m9; do bash "$HERE/../preview/tools_ui.sh" "$OUT/tools_$b" $b 2>&1 | tail -1; done
# The GPS reader, through a stand-in serial port (test/gps_mock replaces Arduino.h and the pins).
g++ -std=c++17 -Wall -Wextra -Wno-unused-function -Wno-unused-parameter -I"$HERE/gps_mock" -I"$HERE/../src" "$HERE/gps_parse_test.cpp" -o "$OUT/gps_parse_test"
"$OUT/gps_parse_test"
# The sound player with the M9's buzzer: both real files, their includes stood in for by the test.
sed '/^#include/d;/^#pragma/d' "$HERE/../src/m9/es8311_codec.h" "$HERE/../src/audio_jingle.h" > "$OUT/jingle_under_test.h"
g++ -std=c++17 -O1 -I"$OUT" -I"$HERE/../src" "$HERE/jingle_player_test.cpp" -o "$OUT/jingle_player_test" -lpthread
"$OUT/jingle_player_test"
# The Burrow: its real screens played and drawn, on both devices.
for b in tdeck m9; do PPM_ONLY=1 bash "$HERE/../preview/burrow.sh" "$OUT/burrow_$b" $b | tail -1; done
# The mesh tools and the Meshtastic visit, the same way.
for b in tdeck m9; do PPM_ONLY=1 bash "$HERE/../preview/meshtools.sh" "$OUT/meshtools_$b" $b | tail -2; done
# Two MeshCore nodes talking, with MeshCore's own code, once a build has fetched it.
LIB="$HERE/../.pio/libdeps/t-deck-rabbit"
if [ -d "$LIB/MeshCore" ]; then
  mkdir -p "$OUT/mc"
  (cd "$OUT/mc" && gcc -O2 -w -c -I"$LIB/MeshCore/lib/ed25519" "$LIB"/MeshCore/lib/ed25519/{add_scalar,fe,ge,keypair,sc,seed,sha512,sign,verify,key_exchange}.c)
  g++ -std=c++17 -O1 -w -DMAX_GROUP_CHANNELS=40 -DMAX_CONTACTS=350 -I"$HERE/mesh_mock" -I"$HERE/../src" -I"$LIB/MeshCore/src" -I"$LIB/MeshCore/lib/ed25519" -I"$LIB/Crypto" -I"$LIB/base64/src" \
    "$HERE/meshcore_chat_test.cpp" "$LIB"/MeshCore/src/{Dispatcher,Identity,Mesh,Packet,Utils}.cpp "$LIB"/MeshCore/src/helpers/{BaseChatMesh,StaticPoolPacketManager,AdvertDataHelpers,TxtDataHelpers}.cpp \
    "$LIB"/Crypto/{AESCommon,AES128,AES192,AES256,BlockCipher,Crypto,Hash,SHA256,SHA512,BigNumberUtil,Ed25519,Curve25519,RNG,ChaCha,Cipher,NoiseSource}.cpp "$OUT"/mc/*.o -o "$OUT/meshcore_chat_test"
  "$OUT/meshcore_chat_test"
else
  echo "(the MeshCore messaging test runs once a build has fetched MeshCore)"
fi
# The update signature, with the T-Deck's own Ed25519 code (MeshCore's), once a build has fetched it.
ED="$HERE/../.pio/libdeps/t-deck-rabbit/MeshCore/lib/ed25519"
if [ -d "$ED" ]; then
  (cd "$OUT" && gcc -O2 -w -c -I"$ED" "$ED"/{add_scalar,fe,ge,keypair,sc,seed,sha512,sign,verify,key_exchange}.c)
  g++ -std=c++17 -Wall -Wextra -DWITH_ED25519 -I"$HERE/../src" -I"$ED" "$HERE/updcore_test.cpp" "$OUT"/*.o -o "$OUT/updcore_sig_test"
  "$OUT/updcore_sig_test"
else
  echo "(the signature check runs once a build has fetched MeshCore: pio run -e t-deck-rabbit)"
fi
# The camera map: with miniz's inflate (the T-Deck uses the ROM's copy). Set ALPR_GZ to a copy
# of https://data.dontgetflocked.com/cameras.geojson.gz to also run the real file through it.
g++ -std=c++17 -O2 -Wall -Wextra -Wno-unused-function -I"$HERE/../src" -I"$HERE/third_party/miniz" \
  "$HERE/alpr_core_test.cpp" "$HERE/third_party/miniz/miniz_tinfl.c" -o "$OUT/alpr_core_test"
"$OUT/alpr_core_test"
