# Blackwood Solo aim, infected and squad reputation

- Worker — Codex, coordinating chat
- Scope — Owner-approved browser Solo iteration under the standing override. No ticket or contract revisions.
- Base — 12b9e794. Existing .gitignore changes and four question notes excluded.
- Files — source/src/{outbreakdirector.h,outbreaksolo.h,server.cpp,serverevents.h,solofactions.h,soloinfected.h,sololives.h,sololoot.h,solorelations.h,weapon.cpp}, source/tests/solorelations.cpp, web/solo/{README.md,index.html,combat.js,combat-scenarios.cjs,radio.js,radio-scenarios.cjs,radio/threat*.ogg,serve.py,telemetry.js} and this note.
- Reference — commit containing this handoff.

## Acceptance evidence

Linux x86_64 VM, Emscripten 7.0.0, headless Chromium with software rendering.

- PASS — Build with `python3 -B web/solo/build.py /tmp/obweb/build-out` and repeat with `--current`. Unmodified Blackwood launched with 16 survivors and 16 walkers.
- PASS — `g++ -std=c++11 source/tests/solorelations.cpp -o /tmp/relations && /tmp/relations` covered escalation, retaliation expiry, engagement and avoidance.
- PASS — `for f in web/solo/*scenarios.cjs; do node "$f" || exit 1; done` covered combat HUD, radio, scoring, telemetry, graphics, music and Director.
- PASS — Temporary instrumented Chromium fixture in /tmp/obweb/aimverify.out. Set camera to (512,572,25), muzzle to (510.48,565.33,23.75), target Walker to (512,556,26.5) and endpoint to (512,472,25). The old line missed, the corrected one hit. Tested centered scope, off-target ray, two overlapping targets, nearer wall, roadblock at (490,474) and clearance above it. Verified pistol body and head damage, frontal and rear Brute hits, Screamer interruption, Stalker dodge state and reputation changes. Holding W+D and firing a pistol matched the local shot record away from spawn.
- NOT RUN — Full round balance, native multiplayer and macOS hardware.

## Implementation status

Blackwood Solo now converges shots, checks cover, retains local shot precision, confirms hits, changes predator durability and reactions, and uses round-specific reputation to inform CPU choices and player warnings. Only the temporary fixture fixed camera and actors or granted a pistol. Hit volumes approximate the animated mesh. Spread still applies.

## Integration and questions

Local confirm and reputation events feed the HUD and Director reporting. Four synthetic team warnings use the existing radio player. No new runtime dependencies or packet format changes. Run ./play-browser.sh, choose Blackwood, take a pistol and compare shots in the open and behind cover. Check Tab after starting a fight and compare with Settings → Director logs after the round.
