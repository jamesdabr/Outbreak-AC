# Blackwood Solo integration review

- Lead /root reviewed MAIN-combat, MAIN-cpu, MAIN-director, MAIN-extraction, MAIN-lives and MAIN-telemetry on 49a1f2ff under the owner's browser Solo override. See the six matching handoffs for individual files and worker checks.
- Integration spans source/src browser client, embedded server, Solo headers, source/tests/soloextraction.cpp and web/solo runtime, scenarios and README. The containing commit records the patch. Pre-existing .gitignore and four question notes are excluded.

## Acceptance evidence

- PASS on Linux with Emscripten and headless Chromium. Run python3 -B web/solo/build.py with an external output directory, then repeat with --current. The production build started from Play solo with 16 survivors, three lives, knife, no confirmed exit and 16 Walkers at 7.8 seconds.
- PASS with node on web/solo/director-scenarios.cjs (21 scenarios and 152,096 combinations), telemetry-scenarios.cjs and music-scenarios.cjs. PASS with c++ -std=c++11 source/tests/soloextraction.cpp -o /tmp/soloextraction and /tmp/soloextraction.
- PASS on 26 controlled combat and lifecycle checks. A Walker at 2.25 units struck after 400 ms. Server and client HP fell from 100 to 86 and the client selected the victim for the damage flash. A second strike reduced downed HP from 50 to 36. Checked friendly protection, enemy finish, queued return, spectator unlock, knife-only return, revive and squad wipe.
- PASS on 14 controlled Director and exit checks. Injected 111 regional shots and advanced the clock with four squads. Observed 76 Walkers at 21 seconds and 96 later. Checked three, two and one exit options at 10, 7 and 5 minutes remaining. Defended for 20 seconds, vacated for 15, resumed with 45 seconds left. Boarding one player kept play active. Filling eight seats ended the round. The saved review contained four strategies and extraction times.

## Implementation status

Combat, population, extraction, lives, tactics and reporting run in browser Solo. The controlled runs used temporary server fixtures with forced positions, damage and clock advances, excluded from the production build. They do not measure organic encounters or frame rates. NOT RUN for a real-time 15-minute round or Mac performance at the increased cap.

## Integration and questions

Reviewed the event bridge, actual infected slot attribution, early squad events, candidate visibility, downed health and client damage feedback. No new runtime dependencies or external services. For a live repeat run ./play-browser.sh, choose Play solo, sustain fire, attempt a revive and defend the confirmed exit. Use Settings → Director logs to copy the complete report for tuning.
