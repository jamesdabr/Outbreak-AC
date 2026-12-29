# Blackwood online co-op

## Play Highway Gate

Run `docker compose up --build` from the repository root. Open [the player menu](http://127.0.0.1:10000/) in two browser windows. The local address works only on this machine. For two different machines, both players need the same HTTPS deployment.

1. Select **Online co-op**. Enter a display name or leave it blank.
2. Choose **Create private room** and send the link to one friend. They open the link and select **Join invited game**. Alternatively, both players choose **Quick Play** to pair automatically. The public queue never fills a private room.
3. Wait for both browsers to load Blackwood. Click the game to capture the mouse. Use **WASD** to move, aim with the mouse, hold **left click** to fire and press **R** to reload. You start with a rifle and unlimited reserve ammunition.
4. Follow the marker north. Stay on the highway and keep both survivors inside the gate for 15 continuous seconds. Leaving the gate resets progress. Hold **F** beside a downed partner for three seconds to revive them. The team loses if everyone goes down or the three-minute timer expires.
5. Use **Esc** and **Back to menu** to leave. A departure during loading cancels the pair. Once the round starts, the remaining player can finish alone. Returning to the menu requires a new room.

This encounter uses the Highway Gate stretch of Blackwood. Full-map Squads and Rogues, the 15-minute Director, scavenging, CPU squads and the multi-exit finale remain in **Play vs CPU**.

## How the game connects

```text
Browser A ─┐                         ┌─ Blackwood files and CPU game
           ├─ HTTPS / WSS ── Caddy ──┤
Browser B ─┘                         └─ /online/* ── local match process
```

[The player](../apps/player/coop.js) shows Online only after a successful same-origin `HEAD /online/v1/status` with `X-Outbreak-Match: 1`. A static export and a standalone player container remain playable against CPUs. The [combined image](../deploy/combined/Dockerfile) runs [Caddy](../deploy/client/Caddyfile) and the match server together. The launcher routes `/online/*` to a loopback port inside the container. The optional split setup connects the same two processes over a private network. See [packaging and Render setup](../deploy/README.md).

[The match service](../services/match/server.cjs) accepts same-origin WebSockets at `/online/v1`. The first message selects `quick`, `create` or `join`. The private code travels in the invite URL fragment and the join message. Anyone with an unused link can take the second seat. Once paired, each player receives a slot, loads the engine and sends `ready`. The server starts the clock after both are ready.

[The simulation](../services/match/game.cjs) advances at 20 Hz. Browsers send movement, aim and buttons. The service computes collisions against [ground generated from Blackwood](../services/match/arena.py), Walker movement, hits, health, reloading, revives, the clock and the outcome. Both clients receive the same snapshots. [The browser renderer](../source/src/onlineview.h) draws the local character, partner and Walkers without running a second simulation.

Use **one match instance**. It holds eight two-player rooms in memory, including waiting and loading rooms. Finding a partner and loading each have a five-minute limit. A restart loses rooms. There is no reconnect, cross-instance routing, persistent identity, ranking or CPU backfill. A private room uses the same running service as Quick Play. Creating a room never starts a container.

## Verify changes

Run `./tests/online/check.sh` with Python 3.10+ and Node 22 to exercise the simulation and WebSockets on loopback. The server uses the repository's vendored WebSocket library. With Compose running, finish a real round and check two independent browser contexts.

```sh
node tests/online/round.cjs
node tests/online/browser.cjs
```

The browser check needs Playwright and Chromium. Set `CHROMIUM_PATH` to override the browser executable. Either script accepts a player URL as its first argument. Run the Quick Play check in an isolated environment because it consumes two public queue entries. Stop the local container with `docker compose down`. Before widening access, test two different networks and measure latency, CPU and bandwidth under concurrent play.

## Local development menu

`./play-browser.sh` keeps the map picker, walkthroughs, diagnostics and the [local lobby prototype](../tools/local/lobby.py). That prototype tests larger Squads and Rogues rosters on one computer and ends at roster lock. It uses the [launcher API](API.md). It is separate from the two-player service.

Run `node tests/solo/menu-smoke.cjs http://127.0.0.1:54614/ http://127.0.0.1:8080/` against the launcher and a [standalone player preview](WORKFLOWS.md). Substitute the launcher URL if the first port is busy.
