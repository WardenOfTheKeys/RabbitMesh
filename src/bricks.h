// RabbitMesh "Burrow Breaker" (Deck > GAME, key g): a brick-breaker in the rabbit's cyberpunk
// style. The game uses bricks_core.h and the shared display uses bricks_arcade.h.
// Messages still arrive while it's played.
#pragma once

namespace bricks {
  void open();
  unsigned long best();        // the best score kept (0: never played), for the Deck tile
}
