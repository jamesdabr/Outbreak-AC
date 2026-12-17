# Blackwood extraction sites B and C

- Worker — Codex in the owner chat
- Assignment — The owner directly extended the ticket exception by instructing Codex to proceed with the next checkpoints. No contract or ticket status changed.
- Base — 362aa4b3. Three previous untracked MAIN-Codex questions were left alone.
- Files — source/src/{browser_map_profile.h,clientgame.cpp,main.cpp,outbreaklayout.h,outbreaksolo.h,server.cpp}, web/solo/{README.md,build.py,checkpoint.py,checkpoint.svg,index.html}, notes/questions/MAIN-Codex-blackwood-sites.md and this handoff.
- Patch reference — The commit containing this note.

## Acceptance evidence

- PASS — Linux x86_64, Emscripten 7.0.0 and headless Chromium. Launch with `./play-browser.sh --no-open` and open the printed URL. Blackwood and Desert each started Gather with 15 CPUs and no reported runtime errors.
- PASS — Select each Blackwood walkthrough start and hold W toward the center. The generator found 1,367 connected waypoints. Each exit center and both passes on either side of A were on the graph.
- PASS — With the SDK active, use `EMCC_CFLAGS=-DOUTBREAK_TEST_PHASE_MS=8500 python3 -B web/solo/build.py "$fresh_directory"`, then `python3 -B web/solo/serve.py "$fresh_directory" --no-open`. In walkthrough, stop within four units of each center and wait. A, B and C each produced a one-winner result. An earlier railway run stopped 4.92 units away and lost. The shortened build retains the normal Gather hint about 10:00.
- PASS — In an accelerated CPU match, Gather withheld the site. Make the run displayed A, the direction and remaining distance while extraction stayed closed.
- NOT RUN — macOS, full 15-minute round, multiplayer, detailed CPU traversal or balance tests.

## Implementation status

The emergency helipad and railway yard are connected to the highway on the same map. The four squad starts are split between the two outer districts. A solo match chooses one random exit. Walkthrough uses the chosen start and destination. Trains and emergency vehicles are static geometry. The surrounding town is unbuilt.

## Integration and questions

Map revision 2 uses generated anchors, markings and a route table sized to the map. The menu and illustrated site plan describe all three destinations. The browser server uses the existing phase clock, extraction radius and packet format. No new dependencies. Owner authorization resolved the scope question.
