# Blackwood Solo controls, reserves and Walker hearing

- Codex in the coordinating chat, under the owner's standing Solo playtest override. No MVP, ticket or network changes.
- Base commit `88e6bb60`. Existing changes to .gitignore and four unrelated question notes excluded.
- Changed `source/src/{physics.cpp,outbreaksolo.h,solohandling.h,soloinfected.h,solowalker.h}`, `source/tests/solowalker.cpp`, `web/solo/{README.md,index.html}` and this handoff.

## Implemented

Tap C to toggle crouch in browser Solo. Releasing input clears the toggle. Blackwood checks both firearm slots for matching ammo, including while a knife or grenade is selected. A matching pickup adds up to 40 pistol, 60 assault or 10 sniper rounds to reserves capped at 120, 180 and 30 respectively. Each type occupies at most one slot. Full reserves leave the pickup in place. CPUs share the same inventory rules.

Walker hearing uses the positions of damaged Walkers, including lethal hits and melee. Each listener must hear two different victims within 48 units over four seconds. Healthy listeners run at 8.32 units per second for six seconds. Idle listeners investigate the second location. The response cannot relay itself or override a faster wounded sprint. The radius, window and duration are provisional playtest choices. No new sound asset, spawn order or change to swipe damage.

## Acceptance evidence

- PASS on Linux. Compile and run each `source/tests/solo*.cpp` using `g++ -std=c++11` and run each `web/solo/*scenarios.cjs` using Node. Six native programs and eight scenario suites passed. The new native test covers range, repeated victims, expiry, extension and reset.
- PASS with Emscripten 7.0.0. Run `python3 -B web/solo/build.py /tmp/obweb/build-out` and repeat with `--current`. Headless Chromium started Blackwood with 16 survivors and 16 common infected and reopened the saved report.
- PASS in two temporary instrumented Chromium runs. The first used real C presses, repeats, release and loss of pointer lock. It placed map guns at the player and checked reapproach, full and partial refills, dropped ammo, draws, swaps, reloads, knife and grenade selection, then staged seven infected to check hearing, targeting, sprint priority and expiry. Damage checks covered armour, down and finish. All 29 checks passed.
- PASS in the second run. Redeploy CPU 04 at 350 seconds, place a pistol at (512,522) and rifle at (512,476). With two empty firearms and the pistol selected, cross the rifle to gain 60 rounds, draw and reload to 30/30. Exhaust both and swap for a sniper. Start a Walker two units away. The first hit occurred at 400 ms and the next swing began 1,050 ms later. Leaving reach during that swing avoided damage. All 23 checks passed.

## Limitations

The extra browser placements and time controls were test-only. Full-round balance and Mac performance remain unmeasured. To play on Mac, run `./play-browser.sh`, select Blackwood and choose Play solo.
