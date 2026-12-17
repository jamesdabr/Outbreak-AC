# Standard Outbreak round

Mode 22 now uses one server-controlled **15-minute round**:

| Elapsed time | Phase | Extraction |
| --- | --- | --- |
| 0:00–4:59 | Gather | Closed |
| 5:00–9:59 | Make the run | Closed |
| 10:00–14:59 | Attempt to exit | Open |
| 15:00 | Results | Closed; no further extraction |

The round starts when the server starts the map. The HUD shows the round countdown,
phase countdown and exit status. Phase changes and results come from the server;
menus and multiplayer pause requests do not stop its clock. Map-vote time arguments
cannot shorten or lengthen this mode. Other game modes keep their existing timing.
Gather provides time to prepare. This mode uses the map's existing pickups.

## Playing on ac_desert

Rebuild both native targets for protocol **-1303**. Enter `/mode 22` and then
`/map ac_desert`. Use `/outbreakroundstatus` to check the clock and exit state.

- The server shuffles four starting areas among the teams each round. Each area
  has four starting positions. A Gather respawn returns you to your team's area.
- The server selects one of three exits. It withholds the chosen location during
  Gather, including from late joiners. At 10:00 remaining the HUD shows direction
  and distance. The marker turns green at 5:00 remaining.
- Enter the marked area alive before time runs out. Standing there when it opens
  also works. The zone has a radius of four engine units and a vertical tolerance
  of two units from the floor. Downed players cannot extract.
- Other maps use stock spawns. A living local host or admin must stand at the
  desired exit and use `/outbreaksetexit` during Gather on those maps. Without
  a marked exit, everyone loses. This command cannot override the ac_desert exit.

## Downed players and revival

Lethal damage puts you down. You can crawl at 22% of normal movement speed.
You cannot fire, jump, collect items or revive another player. Further damage
does not shorten the timer. A living teammate can hold **F** within six units
with a clear view for five seconds to restore 40 health and no armor. Releasing
the key, losing sight, leaving range or going down interrupts the revive.
If F is already assigned, bind another key to `outbreakassist`.

| Phase when downed | Time to revive |
| --- | --- |
| Gather | 60 seconds |
| Make the run | 30 seconds |
| Attempt to exit | 15 seconds |

The timer stays fixed across phase changes. Bleeding out **during Gather**
automatically respawns you. From the start of Make the run, bleeding out
eliminates you until the next round. For example, going down at elapsed 4:45
and bleeding out at 5:45 means elimination. The round deadline takes priority
over bleed-out, and bleed-out takes priority over a tied revive.

Eliminated players follow a living teammate or wait on a fixed camera when
none remain. The server blocks team changes while downed or eliminated.
Disconnecting while downed also forfeits that life. Reconnect restrictions
use the engine's saved score lookup by player name and network address.
This does not establish a persistent identity for players who change either.

## Private server

For a private dedicated-server test, run from the repository root, for example:

```sh
./source/src/ac_server -i127.0.0.1 -f28763 -c20 -Aconfig/outbreak-teams-server.cfg -xYOUR_LOCAL_TEST_PASSWORD
```

Connect clients with `/connect 127.0.0.1 28763`. On the host's client, claim admin
with `/setadmin 1 YOUR_LOCAL_TEST_PASSWORD`, then select mode 22 and ac_desert.
The server handles exit selection automatically.
Team selection and the four-player-per-team cap remain as in teams-test.md.

## Results and reset

Extraction immediately removes that player from active play. They cannot respawn
or continue combat and wait for the shared deadline. At 15:00:

- Extracted players win.
- All other players lose.
- If nobody extracted, everyone loses.
- Arriving exactly at15:00 is too late.

The HUD/console show each connected player's outcome and the total extracted
count. A winner disconnecting after extraction does not erase their recorded win
from that count. The current connection, rather than an account database, owns
its individual outcome; a reconnect receives no prior extraction grant.

After the engine's 10-second results interval, the same map starts another standard
round unless the host queued a different map. Team membership persists; the clock,
exit, life states, spawn assignments and winner count reset.

The server owns timers, revive eligibility by team and distance, and extraction
awards. Movement still uses client-reported positions. The native client checks
line of sight when selecting a revive target. The browser gateway has not been
updated for this protocol.

## Existing checks

The earlier native checks predate the new map layout and life states.
Gameplay verification for this revision is deferred.

With native server build dependencies installed, on Linux:

```sh
make -C source/src CXX=g++ test-outbreak-round
make -C source/src CXX=g++ test-outbreak-teams
```
