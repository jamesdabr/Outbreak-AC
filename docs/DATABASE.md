# Storage and record layouts

The Solo launcher and player export need no database service or migrations. Match state, browser history and lobby membership have separate lifetimes.

## Browser localStorage

Keys are scoped to the browser profile and origin, including the port. A fallback launcher port or a static preview uses a separate store. Return to the original address to see earlier history. Clearing site data removes these records.

| Key | Stored value | Writer and reader |
| --- | --- | --- |
| `blackwood.director.v1.<start>` | JSON round review keyed by start time in Unix milliseconds | [field.js](../apps/player/field.js) saves the round and loads the log selector. |
| `blackwood.runSites` | JSON array of up to four integer plans shared by Squads and Rogues | [director.js](../apps/player/director.js) reads the cycle and appends a plan during Make the Run. |
| `blackwood.music`, `blackwood.radio`, `blackwood.gunfire` | Volume control values as strings | [Menu](../apps/player/index.html) and [gunfire.js](../apps/player/gunfire.js). |
| `blackwood.showFps` | `1` enabled or `0` disabled | Local menu FPS control. |

Round records include start, mode flag (`rogues`), build, seed, rolls, caps, elapsed time, outcome, log lines, omitted count and a review with telemetry and graphics. Optional opportunities capture mid-round activity. An unfinished round is marked `Interrupted`. A review cannot restore the simulation.

The log selector scans matching keys in reverse lexical order. Saving retains the current round and up to four others. Storage pressure can evict older rounds sooner. The rolling log drops old lines above 260,000 characters while keeping summary metrics.

Each rotation plan encodes the supply district as `plan % 4` and recon district as `plan >> 2`. Valid plans are integers from 0 through 15 with different districts. Invalid or unreadable history starts an empty cycle.

## Launcher memory

[Lobby](../tools/local/lobby.py) serializes requests under a lock. Its two dictionary lookups are the only indexes for membership.

- `rooms[code]` holds mode, private flag, ordered members, optional countdown deadline and locked flag.
- `room.members[token]` holds a display name, join time and last-seen time. Both times and the deadline use the server's monotonic clock. Names need not be unique.
- The first remaining member is host. Quick Play scans rooms in creation order. Each valid text-object request prunes expired memberships, removes empty rooms and updates countdowns before applying the action.

Restarting the launcher discards all rooms. Reloading a game discards the tab's live simulation. Neither action clears browser history.
