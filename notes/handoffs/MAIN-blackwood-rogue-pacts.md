# Blackwood Rogues solo playtest

- Codex in the coordinating chat, working under the owner's standing browser Solo exception. The owner selected 32 CPU rivals, optional two-person pacts broken by friendly fire and unlimited lives until extraction. No ticket status or MVP contract changed.
- Base commit `075ba06f`. The commit containing this note carries the implementation. Existing launcher, packaging, deployment, supply-test, ignore-file, root README and unrelated note edits were excluded.
- The engine changes are in `source/src/{browser_map_profile.h,clientgame.cpp,main.cpp,outbreakdirector.h,outbreaksolo.h,protos.h,rendermodel.cpp,server.cpp,serverevents.h,solofactions.h,sololives.h,solomissions.h,solopacts.h,solorogues.h,solorunstate.h,soloshotgun.h,solosquad.h,solosurvival.h,solotactics.h}`.
- Browser changes are in `web/solo/{README.md,checkpoint.py,combat.js,director.js,field.js,index.html,telemetry.js}`. Tests are in `source/tests/solo_pacts.cpp` and `web/solo/{checkpoint_rogues_test.py,combat-scenarios.cjs,rogues-scenarios.cjs}`.

## Implementation

Blackwood defaults to Squads. Selecting Rogues starts 33 separate survivors on shuffled, connected pads. Each CPU makes its own supply, combat and exit decisions. Nearby willing pairs can cooperate. The human pairs only on T with a valid visible offer. The embedded server validates the displayed survivor again. A pact grants a marker, shared recon and revival access. Damaging a partner breaks the pact and blocks that pair for the rest of the round. The breaking hit earns no enemy points. Ordinary rival damage blocks a pact for one minute.

A lone casualty queues immediately before the exit opens. A standing partner can revive a downed survivor in any phase. Early returns preserve pacts even when both partners fall. Pending returns complete by 05:00 remaining. Permanent death and boarding release a partner. Director capacity uses groups and individual survivors. Extraction and scores are personal. The browser saves the mode and pact events with the review.

## Acceptance evidence

Linux x86-64, Emscripten 7.0.0, headless Chromium, GCC 13.3 and Node 26.13. The browser checks used the tracked build and serving scripts with the changed source and web files. Local packaging changes were excluded.

- PASS. Build via `./play-browser.sh --no-open` on a clean checkout and open the printed URL. Select **Blackwood → Rogues → Play solo**. Hold Tab to see **1 | 33**. The browser ran through 39 seconds with 33 contenders in 31 groups and 115 common infected at the last sample. Reload and open **Settings → Director logs** to see the Rogues round and CPU 32. Returning to Blackwood from Desert reset selection to Squads. A separate default launch had 16 survivors and saved its review.
- PASS. `python3 -B web/solo/checkpoint_rogues_test.py` and `python3 -B web/solo/checkpoint_passes_test.py` validated connected starts, weapon access, separation over 120 units and existing road access.
- PASS. `for f in source/tests/solo*.cpp; do g++ -std=c++11 "$f" -o /tmp/outbreak-check && /tmp/outbreak-check || exit 1; done` ran nine programs. `for f in web/solo/*scenarios.cjs; do node "$f" || exit 1; done` ran eleven suites including 2,377,760 Director population combinations.
- PASS with staged inputs. A separate temporary WebAssembly test build ran 39 checks on the embedded server and HUD. It positioned survivors, injected a T key event with simulated pointer lock, applied damage, advanced the clock and supplied a spawn acknowledgement for a single-frame sequence. Checks covered CPU 32, stale offers, no third member, two-way rescues, friendly fire and retaliation, multiple returns, a downed pair, the cutoff, 17 seats for 33 survivors in 31 groups and separate boarding. Another browser run injected lethal damage and let the actual 20-second human return and spawn acknowledgement complete. Both server and client returned alive. These probes were excluded from the game build.

## Integration and limits

The playlist flag, player groups, pact requests and HUD events are local to browser Solo. No new dependencies, external assets or online mode. The normal HUD and Director keep the 384 common infected limit. A full uninterrupted 15-minute round on macOS, frame-rate targets and gameplay balance remain unverified.
