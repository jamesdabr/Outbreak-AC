# Online Blackwood

Run `docker compose up --build` from the repository root. Open [the player menu](http://127.0.0.1:10000/) in two browser windows. The loopback address works on one machine. Players on different machines need the same public game URL.

| Mode | Humans | CPUs | Starting arrangement |
| --- | --- | --- | --- |
| Squads | 2 | 14 | You share a four-person squad with two CPUs. Three rival squads compete for seats. |
| Rogues | 2 | 30 | You start separately. Face a willing survivor and press **T** for a pact. Two humans must both agree within five seconds. |

1. Pick **Squads** or **Rogues**, then **Play online**. Enter a display name or leave it blank.
2. Choose **Create private room** and send the link to one friend. They select **Join invited game** and inherit the creator’s mode. For **Quick Play**, both players select the same mode. The public queue never fills a private room.
3. Once both browsers load, click the game to capture the mouse. Start with a knife, use **E** to scavenge, and equip a gun with **1** or **2**. Hold **F** beside a downed teammate to revive them.
4. Follow the [Blackwood round](WORKFLOWS.md#play-a-blackwood-round). Gather gear, check the map with **Caps Lock**, and defend the confirmed exit for 60 seconds. Every survivor needs a seat.
5. Use **Esc** and **Back to menu** to leave. A departure during loading cancels the pair. Once play begins, the other survivor can finish the round. Returning requires a new room.

## How the game connects

```text
Browser A ─┐                         ┌─ Blackwood files and CPU game
           ├─ HTTPS / WSS ── Caddy ──┤
Browser B ─┘                         └─ /online/* ── local match process
```

[The player](../apps/player/coop.js) shows Online only after a successful same-origin `HEAD /online/v1/status` with `X-Outbreak-Match: 1`. A static export and a standalone player container remain playable against CPUs. The [combined image](../deploy/combined/Dockerfile) runs [Caddy](../deploy/client/Caddyfile) and the match server together. The launcher routes `/online/*` to a loopback port inside the container. The optional split setup connects the same two processes over a private network. See [packaging and Render setup](../deploy/README.md).

[The match service](../services/match/server.cjs) accepts same-origin WebSockets at `/online/v1`. The first message selects `quick`, `create` or `join`. The private code travels in the invite URL fragment and the join message. Anyone with an unused link can take the second seat. Once paired, each player receives a slot, loads the engine and sends `ready`. The server starts the clock after both are ready.

[The Node service](../services/match/game.cjs) creates a separate WebAssembly instance per room. Its [engine](../source/src/matchauthority.h) uses Blackwood’s collision map, navigation routes, survivor and infected logic, inventory, mission and extraction rules. The same [Director](../apps/player/director.js) and [scoring code](../apps/player/telemetry.js) run on the server. Browsers send controls. The server advances in 50 ms steps and sends each player their own inventory, recon and nearby actors.

Keep **one match instance**. It holds up to three rooms in memory, including waiting and loading rooms. Finding a partner and loading each have a five-minute limit. The limit bounds concurrent simulations and does not guarantee real-time play on every CPU allocation. A restart loses rooms. There is no reconnect, cross-instance routing, persistent identity, ranking or replacement for a disconnected player.

## Verify changes

Run `./tests/online/check.sh` with Python 3.10+, Emscripten 7.0.0 and Node 22. To reuse a built server, set `OUTBREAK_ENGINE` to the absolute path to `engine.cjs` alongside `engine.wasm`. The checks include a full round driven by the engine clock. With Compose running, use these commands to check Quick Play and a private invitation.

```sh
node tests/online/round.cjs
node tests/online/browser.cjs
```

The browser check needs Playwright and Chromium. Set `CHROMIUM_PATH` to override the executable. Both scripts accept a player URL as their first argument. Run the Quick Play check in an isolated environment because it consumes public queue entries. Stop the local container with `docker compose down`.

## Local development menu

`./play-browser.sh` keeps the map picker, walkthroughs, diagnostics and the [local lobby prototype](../tools/local/lobby.py). That prototype tests larger Squads and Rogues rosters on one computer and ends at roster lock. It uses the [launcher API](API.md). It is separate from the two-player service.

Run `node tests/solo/menu-smoke.cjs http://127.0.0.1:54614/ http://127.0.0.1:8080/` against the launcher and a [standalone player preview](WORKFLOWS.md). Substitute the launcher URL if the first port is busy.
