# Blackwood Solo · Make the Run

- Codex in the coordinating chat, owner-directed Solo playtest work under the standing ticket override. No ticket or multiplayer contract changes.
- Base `c72104ac`. Preserved the unrelated .gitignore edit, earlier questions and cap/revive handoff.
- Engine files in `source/src` include outbreakdirector.h, outbreaksolo.h, server.cpp, solohandling.h, solomissions.h, solorun.h, solorunstate.h and solotactics.h. Native timing tests are in `source/tests/solorun.cpp`.
- Browser files in `web/solo` include README.md, checkpoint.py, director.js, field.js, index.html, radio.js, radio-scenarios.cjs, run-scenarios.cjs and four new Command recordings in radio/ (ops, cache, intel and salvage).

## Implemented

- The Director chooses a supply hub using live squad positions and the round seed. The siren is in a nearby building. The recon station is in a different district. Hold M for instructions and current stock. The nearby markers also appear on the radar.
- Each cache offers six ordinary pickups shared by all squads. The first runs from 09:30 to 08:00 and the second from 06:45 to 05:15 at the publicly eliminated exit. The generator reserves the last seven groups of six map items. Keep this block last when adding map entities. Normal scavenging and respawn timers remain independent.
- Five uninterrupted seconds at the recon station grant the same pair of possible exits that everyone sees at 07:00, up to 30 seconds early. CPU route decisions use information known to their own faction. Rogues have separate knowledge.
- Three seconds at the siren start up to 45 seconds of sound followed by a 45-second cooldown. Every two seconds it draws Walkers within 120 units that lack a current target. It does not change population, interrupt attacks or override Predator behavior. Everything closes when the final site is confirmed.
- No new runtime dependencies. Command uses the existing offline Kokoro voice blend and signal processing. The siren uses Web Audio. Saved reports include a Make the Run section.

## Acceptance evidence

- PASS on Linux with GCC, Node and Emscripten 7.0.0. Run each `source/tests/solo*.cpp` with `g++ -std=c++11` and each `web/solo/*-scenarios.cjs` with Node. Seven native programs and nine browser scenario suites passed. Tests cover every final/alternate pairing, cache windows, interrupted holds, placement, radio timing and replay.
- PASS with `python3 -B web/solo/build.py /tmp/obweb/build-out` and the same command with `--current`. The generator validated a connected route to all terminals and pickups. Four new Ogg files decoded with correct durations and no clipped samples.
- PASS in a temporary instrumented headless Chromium build. The test advanced the match clock, placed actors at real locations and used browser key presses for M and E. All 41 checks passed across hidden stock, CPU collection, no duplicate claims, interruption, private intel, Rogue separation, CPU interactions, diversion exclusions, second cache, depletion and extraction cleanup. Reopened the saved report after reload. An earlier version failed at the browser argument limit. The final build uses a named Emscripten function and the full scenario passed after that fix.

## Reproduction and limits

Run `./play-browser.sh`, choose Blackwood and Play solo, then hold M during Make the Run. Visit the blue ring and hold E. Try the orange ring when there are Walkers nearby. Review Settings → Director logs → Make the Run after the match. The staged browser tests used temporary positions and clock changes outside the repository. Organic CPU participation rates, full-round balance and performance on Mac remain unmeasured.
