# Blackwood player menu and multiplayer plan

## Try the first build

Run `./play-browser.sh` for the local menu. Select Blackwood, then Squads or Rogues. VS CPU launches the existing browser simulation. The map picker, walkthrough, soundtrack preview, FPS display and Director logs remain local tools.

Choose **Online → Create private room** and open the invite in a second tab on the same computer. The second player can enter a name and join. The first player can lock the roster once someone joins. If the host leaves, the next participant becomes host. The link grants entry to an open room. Each tab receives a separate membership token.

For **Quick Play**, open two tabs on the same launcher URL, select the same mode and join the queue in both. The local server puts players into the oldest open public room for their mode. The second arrival starts a 30-second countdown. More players can join during it. Losing the second player cancels it. A lone player who has waited 30 seconds can explicitly leave and start a CPU game.

These are prototype settings. The [lobby](../web/solo/lobby.py) calculates vacant seats from 16 in Squads and 33 in Rogues. [Solo](../source/src/solopacts.h) now caps Rogues at 32 including the player. With two human members the Rogues lobby therefore shows 31 CPU seats, one more than would fit in Solo. A locked room stops accepting players. No bots spawn or game starts there. Membership expires after 15 seconds without a poll. Rooms are in memory and disappear on restart. The launcher binds to loopback, so invites work only on the same machine.

## Player package

Run `./deploy/build-client.sh` with a fresh output directory, then preview with `python3 -m http.server 8080 --bind 127.0.0.1 --directory deploy/out/site`. Open `http://127.0.0.1:8080/`. The default output directory must not already exist. Pass a new path as the first argument to build again and serve that path instead.

The exporter removes local HTML regions and omits the lobby client. Both builds use the same engine and gameplay scripts. Only Blackwood Squads and Rogues against CPUs appear in the player menu. Verify both launch and settings work. Before public distribution, confirm asset permissions and review the bundled data separately from the visible menu.

Run `python3 -B web/solo/site_files_test.py` and `python3 -B web/solo/lobby_test.py` for packaging and matchmaking checks.

With Playwright and Chromium available, run the two-browser check against both running servers. Substitute the launcher URL printed by the local script if the default port is busy. Set `CHROMIUM_PATH` to use a custom browser executable.

```sh
node web/solo/menu-smoke.cjs http://127.0.0.1:54614/ http://127.0.0.1:8080/
```

## Next milestones

1. **Shared Blackwood match.** Trace the browser-embedded simulation and move match ownership to a headless process. Start with two clients on one map. Give each a distinct player slot and send inputs to the server. Verify movement, damage, loot, CPU decisions and the extraction clock agree on both clients. The existing native Desert test alone cannot demonstrate this.
2. **Private playtest.** Connect a locked room to one supervised match. Issue short-lived per-player admission tickets, validate them at the WebSocket gateway and keep native game ports private. Implement disconnect, rejoin, match end and cleanup. Verify a host leaving cannot terminate the other player's round. Test a second machine before exposing Online.
3. **Render staging.** Serve the player package as a static site. Run the lobby API, gateway and supervised match on one Docker web service initially. Configure allowed origins, capacity, health checks and shutdown handling. A room is an in-memory record, so creating one requires no Render deployment. Start with one active match and show a busy state when full. Measure CPU, memory, latency and bandwidth before raising capacity.
4. **Quick Play release.** Reuse private match admission for public rooms. Confirm human limits, team allocation and CPU backfill against the shared simulation. Add abuse controls, connection limits and queue metrics. Test the last seat, canceled countdowns, concurrent starts, a full server and restart recovery. Enable public matchmaking only after these pass. Multiple instances will also need shared room discovery and routing to the instance hosting each match.
