// RabbitMesh "Burrow Breaker" (Deck > GAME, key g): a brick-breaker in the rabbit's cyberpunk
// style. The game is bricks_core.h, its picture bricks_draw.h (art: bricks_art.h). The mesh carries on underneath:
// messages arrive and show as usual while it's played.
#pragma once

namespace bricks {
  void open();
  unsigned long best();        // the best score kept (0: never played), for the Deck tile
}
