# Blackwood Solo returns and V-19 CS

- Codex in the coordinating chat, owner-directed Solo playtest under the standing ticket override. No ticket, contract or multiplayer changes.
- Base `00b1bb68`. Left the existing ignore edit, questions, earlier handoff and concurrent deployment work separate.
- In `source/src` the changes cover entities.cpp, outbreakdirector.h, outbreaksolo.h, rendermodel.cpp, server.cpp, server.h, solohandling.h, soloinfected.h, sololives.h, sololoot.h, soloreturn.h, soloshotgun.h, solotactics.h and weapon.cpp. The timing test is in `source/tests/soloreturn.cpp`.
- In `web/solo` the changes cover README.md, checkpoint.py, survivor.py, combat.js, director.js, index.html, radio.js, radio/confirmed.ogg, telemetry.js and the combat, director and telemetry scenario files.

## Implemented

- A finish or bleed-out queues a return while someone on the squad is standing. Gather gives a 20-second wait and Make the Run gives 30 seconds. Returns are unlimited. A wipe cancels all outstanding returns. Rogues cannot return.
- At 05:00 the server resolves outstanding returns before counting seats. A local spawn that still awaits acknowledgement counts toward seats. Only a fresh position can count toward defending the exit. New deaths are permanent. A teammate can still revive a downed survivor.
- The Solo HUD, logs and new Command recording explain the cutoff. The existing 100-point full-lives escape bonus now checks for no deaths and retained squad membership.
- Four public V-19 pickups share the regular ammo entity type. The generated Blackwood map tags them in the unused second attribute. The two firearm slots, carry models, sound, wheel, reload, CPU selection, automatic spare ammo, hit markers and feed support the stock shotgun. It starts at 7/14 and holds 42 spare. The 63 pellets resolve against cover and the nearest body on each ray before damage is applied once per victim. The original rings and proximity bonus apply. Infected head pellets get double ring damage. A majority of the pellet damage must hit the head for the headshot marker.

## Acceptance evidence

- PASS on Linux x86_64 with Emscripten 7.0.0. Run `python3 -B web/solo/build.py /tmp/obweb/build-out` followed by the same command with `--current`. Headless Chromium loaded a regular Blackwood match with 16 survivors and 16 initial Walkers. Reloading and opening the saved Director report succeeded.
- PASS for each `source/tests/solo*.cpp` compiled separately with `g++ -std=c++11` and run, and each `web/solo/*scenarios.cjs` run with Node. Return boundary cases include one millisecond before the cutoff and exactly at it.
- PASS for 29 staged checks in a temporary instrumented browser build. Forced deaths produced five successive returns, a wipe erased a queue, and a Rogue stayed out. A human and CPU finished their waits together on the tick crossing 05:00. The Director saw 11 survivors on three squads after four players were wiped and a Rogue died. A final-phase revive succeeded and the next finish was permanent. Equipment checks covered all four map pickups, models, reserve limit, CPU draw, cooldown, reload, close PvP, multiple Walkers, blocked pellets and a target behind another Walker.
- PASS for staged Chromium input. Pressing E stowed the V-19, 2 equipped it, a mouse click triggered shotgun audio and killed a Walker, R reloaded 6/14 to 7/13, and the wheel switched both ways. A forced death at 05:05 showed a five-second countdown followed by a live local player with only the knife and the Final life HUD.
- Local evidence under `/tmp/obweb` includes shotbuild2.log, shotchecks.log, shotdir.log, finalshot.log, shotlife.out and shotplay.out. The forced setups and time jumps are excluded from the game.

## Integration and limitations

Run `./play-browser.sh` and choose Blackwood Solo. Look for a shotgun at School & clinic, Market Square, Pine Trail or Freight Road. Use E and the indicated slot or mouse wheel. To exercise a wipe, let the last standing teammate go down during a return countdown. To check the cutoff, have a teammate survive while you die within the last 30 seconds of Make the Run.

A full unassisted round on macOS and live balance tuning remain untested. Browser checks used software rendering and do not establish Mac frame rates.
