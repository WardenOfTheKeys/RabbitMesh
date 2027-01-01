# The character and themes

The rabbit on the lock screen, at startup, at power-off, in the Deck's banner and on his own page is one drawing: Thumper in his radio jacket, facing you, packed once in `src/warren_art.h` with a color set and a scene for each of the nine themes.

![lock screen](rm-ui-lock.png)

- **Lock screen** (`src/rabbitmesh_face_draw.h`; `LockView` in `src/home.cpp` decides what he says and when): he stands in the middle of the theme's moving scene, with the clock, the date and the unread count to his left. His speech bubble opens to his right, and a line runs along the bottom.
- **Visor:** a glint sweeps across it. He blinks, smiles after a poke, droops when the battery is low, and gets dizzy when he's been poked too often.
- **Poke him** (tap him on the T-Deck; on the M9 a letter or an arrow, with "unlock with center or round keys" on) and he hops and answers.
- **Locking and unlocking:** one bright line sweeps across, revealing the next screen.

`bash preview/system.sh OUT m9` (or `tdeck`) draws all of it on a computer, in every theme, and checks it.

## Themes

RabbitMesh offers nine themes, all its own: three for every day, and six holidays.

| Theme | Lock scene |
|---|---|
| Neon Rabbit (default) | the rainy neon city |
| Red Team | a data centre after hours: racks with blinking status lights, cable trays, a turning red beacon; with something unread a rack's alarm strobes |
| Blue Team | a security operations centre: a wall of monitors (logs, traffic graphs, radar, attack arcs over a map) and analysts' desks; with something unread a screen flashes ALERT |
| Halloween | a purple night, a huge moon, bats, fog, jack-o'-lanterns along the kerb; he's in a witch's hat and cape, a ghost floating along beside him |
| Thanksgiving | an amber dusk, a low harvest moon, leaves blowing down the street; he's in a pilgrim's hat and coat |
| Christmas | snow, lights strung over the street, neon trees; he's in Santa's hat and coat |
| New Year's | fireworks over the skyline in gold, silver and magenta; he's in a party hat and a gold-trimmed coat |
| Easter | a pastel dawn, glowing eggs and flowers along the kerb |
| 4th of July | fireworks in red, white and blue; he's in a stars-and-stripes cap and jacket |

![The nine themes](rm-ui-seasonal.png)

On a holiday he says the season's lines a third of the time ("Trick or treat, choom!", "Snow on the antennas."). Each theme has its own sounds. The upstream firmware's themes stay in its table only so that saved theme ids and backups keep their numbers; any saved id that isn't one of these nine shows Neon Rabbit.

The walking rabbit from before v0.3.2, and how he was made, is in [earlier-rabbit/](earlier-rabbit/README.md).
