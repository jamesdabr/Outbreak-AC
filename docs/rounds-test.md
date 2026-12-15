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
Gather/Make the run currently provide the timing and instructions; this change
adds no new gathering items or travel mechanics.

## Marking the prototype exit

For the initial playtest, the host/admin marks one exit during Gather. No map edit
or asset generation is required. Use a rebuilt native client and server, protocol
**-1302**. Older binaries need rebuilding.

For a one-client local test:

1. `/mode 22`, then `/map ac_desert`.
2. Once spawned, stand where the exit should be and run `/outbreaksetexit`.
   The server uses your latest accepted foot position, and a particle ring marks
   the area. If it reports that you must be alive/on the map, wait for spawning to
   finish and retry.
3. Move away. Check `/outbreakroundstatus`: it reports Gather and extraction closed.
4. At elapsed 5:00 the phase becomes Make the run. At elapsed 10:00 the phase becomes
   Attempt to exit and the ring turns green. The HUD uses text as well as color.
5. Enter the ring while alive, before elapsed 15:00. A player already waiting in
   the zone when it opens also extracts. The zone has radius 4 engine units and
   vertical tolerance 2 units around the marked foot position.

Only the local host or a dedicated-server admin may mark/move this exit, and only
while Gather is active. Later-phase attempts are rejected. If no exit is marked,
there is nowhere to extract and everyone loses at expiry.

For a private dedicated-server test, run from the repository root, for example:

```sh
./source/src/ac_server -i127.0.0.1 -f28763 -c20 -Aconfig/outbreak-teams-server.cfg -xYOUR_LOCAL_TEST_PASSWORD
```

Connect clients with `/connect 127.0.0.1 28763`. On the host's client, claim admin
with `/setadmin 1 YOUR_LOCAL_TEST_PASSWORD`, select mode22/ac_desert, then mark the
exit while alive. Ordinary clients cannot set the zone or send round-state grants.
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
exit marker, extraction flags and winner count reset. Mark the exit again during
Gather. Changing the map also resets these fields. Non-extracted players otherwise
retain the engine's current combat/respawn behavior; further life-state rules are
separate work.

Timing, exit availability and extraction awards are server-owned. Movement still
uses the engine's existing client-reported position path; full movement validation
remains separate work. The server requires a fresh accepted position for extraction.
This native milestone has not been rebuilt/playtested through the browser gateway.

## Verification

With native server build dependencies installed, on Linux:

```sh
make -C source/src CXX=g++ test-outbreak-round
make -C source/src CXX=g++ test-outbreak-teams
```

The round tests cover the exact production 300000/600000/900000 ms boundaries,
closed/open exit, no/one/multiple winners, host permissions, dead/stale positions,
deadline rejection, terminal combat/spawn suppression, snapshots, disconnect and
reset. Server tests use simulated local clients, not human players.

An explicit build-only `OUTBREAK_TEST_PHASE_MS` can accelerate a paired native
smoke test; both server and client timing units must use the same value. Default
builds always use 300000 ms per phase. No runtime/player setting changes the baseline.
The recorded automated network test used separate `*-fast` binaries with 10000 ms per
phase; this verifies transitions/replication, not a 15-minute wall-clock playtest.
