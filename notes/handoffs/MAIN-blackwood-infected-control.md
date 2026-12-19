# Blackwood Solo infected tactics and movement

- Worker — Codex, coordinating chat
- Scope — Owner-approved browser Solo iteration under the standing override. No MVP, ticket or multiplayer changes.
- Base — b2b8a26c. Existing .gitignore edits and four unrelated question notes excluded.
- Files — source/src/{outbreakdirector.h,outbreaksolo.h,physics.cpp,rendergl.cpp,soloinfected.h,solocontrol.h,solosurvival.h}, web/solo/{README.md,build.py,combat.js,crawler.py,director-scenarios.cjs,director.js,farmhand.py,field.js,index.html,infected-scenarios.cjs,music.js,telemetry.js} and this note.

## Implementation

Crawlers share Walker slots and can emerge from surviving leg hits. Director tactics use isolation, stationary time and grouping. Stalkers can pounce and pin, Screamers alternate rally and acid, and the extraction Apex adds knockback, rally and rampage. Brutes retain charge and slam. Human and CPU movement uses the strongest restriction with protection after a physical hold. The HUD and Director reports describe movement effects. See web/solo/README.md for controls and initial tuning.

## Verification

- Built with Emscripten on Linux via python3 -B web/solo/build.py /tmp/obweb/build-out and checked --current. Launched the unmodified build in headless Chromium, entered Blackwood with 16 survivors and 16 common infected, and saved an interrupted report. Verified each of four Crawler detail meshes has 168 frames with floor minimum zero in game.data.
- Ran every web/solo/*scenarios.cjs with Node, including infected-scenarios.cjs and 152096 population combinations. Compiled and ran each source/tests/solo*.cpp with g++ -std=c++11. All passed.
- Temporary instrumented Chromium build passed 21 checks. It staged actors near Highway Gate, advanced attack times and supplied escape taps directly. Checks covered phase caps, ankle damage and speed, CPU and human movement factors, overlapping acid, release, immunity, pounce, CPU struggle, scream redirection, throat interruption, fixed spit target, Apex damage and rampage, pistol leg conversion and reset. The fixture and posed model preview are outside the release.
- Manual replay — Run ./play-browser.sh, start Blackwood, separate from the squad and watch for the crouch. Try escaping a pin with four E presses. Move out of acid, aim low at Walkers and inspect the resulting Movement and Abilities entries under Settings → Director logs.

## Outstanding

No complete 15-minute Mac run or hardware performance measurement. The staged checks do not measure natural encounter frequency or physical keyboard timing. Crawler placement ranks existing safe sites without dedicated map markers.
