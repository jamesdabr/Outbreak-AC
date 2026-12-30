# Online Blackwood

Run `docker compose up --build` from the repository root. Open [the player menu](http://127.0.0.1:10000/) in two browser windows. For players on different machines, use the same public game URL.

| Mode | Private players | CPUs | Starting arrangement |
| --- | --- | --- | --- |
| Squads | 2–16 | 0–14 | Four squads of four. The first four people join the same squad. Each subsequent group of four joins the next squad. |
| Rogues | 2–16 | 16–30 | Everyone starts independently. Face a willing survivor and press **T** to propose a pact. Two humans must choose each other within five seconds. |

1. Choose **Squads** or **Rogues**, then **Play online**. You can enter a display name or leave it blank.
2. For **Quick Play**, two people searching in the same mode pair automatically. For a **private room**, create the room and share its link. Up to 15 guests can use the same link. Anyone who has it may join before the roster locks. Guests inherit the host's mode.
3. Guests select **Ready up**. The host selects **Start match** when the roster is complete. CPUs fill open slots. Loading shows the map and model stage, then the number of players synchronized. The countdown starts after every browser has drawn its first frame.
4. Click the game to capture the mouse. You start with a knife. Use **E** to scavenge and **1** or **2** to equip a gun. Hold **F** next to a downed teammate to revive them. Follow the [Blackwood round](WORKFLOWS.md#play-a-blackwood-round). Check the map with **Caps Lock**, defend the confirmed exit for 60 seconds and board before the seats fill.
5. Use **Esc** and **Back to menu** to leave. Guests can leave an unlocked private room. The host leaving closes that lobby. A departure during loading cancels the start. Once play begins, the remaining survivors can finish even if the host leaves. Rejoining requires a new room.

## What runs where

The [combined image](../deploy/combined/Dockerfile) runs [Caddy](../deploy/client/Caddyfile) and the Node gateway on one service. Caddy serves the game and forwards same-origin WebSockets to the gateway over loopback. The optional split setup connects the same processes across the private network. See [packaging and Render setup](../deploy/README.md).

The [player](../apps/player/coop.js) checks `HEAD /online/v1/status` for `X-Outbreak-Match: 1` and `X-Outbreak-Protocol: 2`. Static exports work against CPUs. Both protocols use `/online/v1`. New browsers send version 2 with their first message. The [gateway](../services/match/server.cjs) keeps legacy two-person rooms separate. Refresh both browsers if an invite reports different versions.

The gateway owns invitations, connections and the roster. It reserves one of three match slots during loading. One match with more than two human players may run at a time. Up to 12 waiting lobbies can coexist independently. A busy private party can retry Start while its lobby is open. Waiting and loading each have a five-minute deadline. Rooms live in memory on **one match instance**. A service restart ends them.

Each [worker](../services/match/worker.cjs) owns a [Blackwood engine](../source/src/matchauthority.h), Director and scoring state. Every 50 ms, the server resolves ten movement slices, shooting, AI and round progress. It filters each player's view and keeps inventory, aiming information and recon private. It resolves hits against current server positions. There is no target rewind.

The browser uses [shared movement](../source/src/onlinemotion.h) to show local actions between updates. Predicted firearm feedback includes sound, kick, animation and provisional ammo. Blood and flinches require confirmed infected impacts. If the connection stalls, movement prediction stops after at most 240 ms. After a recovery warning, release and press the controls again. Each player gets fresh full states with their own acknowledgements. A slow player can skip obsolete views without holding up the others.

## Verify changes

Run `bash tests/online/check.sh` with the project's Emscripten, Python and Node toolchain. Set `OUTBREAK_ENGINE` to the absolute path to a matching `engine.cjs` beside `engine.wasm` to reuse a build. Run the following in an isolated local environment. The browser and Quick Play checks use a running player service. The network workload creates its own loopback service.

```sh
python3 -B -m services.match.build /tmp/blackwood-match
export OUTBREAK_ENGINE=/tmp/blackwood-match/engine.cjs
node tests/online/benchmark.cjs rogues 120 1 2
node tests/online/network.cjs
node tests/online/round.cjs
OUTBREAK_RTT=80 node tests/online/browser.cjs
OUTBREAK_FULL_ROUND=1 OUTBREAK_MODE=squads OUTBREAK_RTT=80 node tests/online/browser.cjs
```

Benchmark arguments are mode, simulated seconds, seed, number of human slots and optional protocol version. Use 900 seconds for a full round. The browser check needs Playwright and Chromium. Set `CHROMIUM_PATH` to select a local executable. The browser and Quick Play scripts accept a player URL as their first argument. The delay relay only accepts loopback destinations.

Run `Module.coop.diagnostics()` in the browser console during a match to inspect a bounded local sample buffer, the latest predicted pose, outstanding controls and the retired input count. Use `inputFrame` and `confirmedFrame` for event-to-frame submission times. A frame submission is a proxy for display latency. A `room` sample reports the server's previous update duration, clock lateness, skipped states and echo timing. Its optional `ack` array records the last retired sequence in a batch, worker queue delay, wait to tick and time from simulation completion to view preparation. These durations use monotonic clocks on the machine where each was measured. `correction` compares a new checkpoint with a previously predicted slice when they overlap. The buffer excludes lobby codes and player names.

## Local development

`./play-browser.sh` retains the map picker, walkthroughs, diagnostics and [local lobby prototype](../tools/local/lobby.py). The prototype exercises roster lock on one computer and uses the [launcher API](API.md). For a complete online game, use the combined player service.

Run `node tests/solo/menu-smoke.cjs http://127.0.0.1:54614/ http://127.0.0.1:8080/` against the launcher and a [standalone player preview](WORKFLOWS.md). Substitute the launcher URL if the port is busy.
