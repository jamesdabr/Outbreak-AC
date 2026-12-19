# Blackwood Solo CPU scavenging and redeployment recovery

- Worker — Codex, coordinating chat. Owner requested P2 of the Solo playtest review under the standing Solo override.
- Base — de6947c5. Existing .gitignore changes and unrelated question notes excluded.
- Files — source/src/{outbreaksolo.h,solosupply.h,solotactics.h}, source/tests/solosupply.cpp, web/solo/{README.md,telemetry.js,telemetry-scenarios.cjs} and this handoff.

## Implemented

A CPU with no ammunition in either firearm slot can temporarily search beyond formation distance. It ranks real spawned weapons, respects squadmates' current destinations, allows urgent adjacent healing and retries elsewhere after seven seconds without progress. Search limits are 300 units normally, 65 during retreat and 20 outside the final defense perimeter. No scavenging route overrides boarding. Normal grouping resumes when armed. Loaded weapons take precedence over reloading an empty primary. The first loaded firearm ready in hand is recorded separately for the start and each redeployment. No free equipment, map stock or player pickup changes.

## Verification

- Run every web/solo/*scenarios.cjs under Node and compile and run each source/tests/solo*.cpp with g++ -std=c++11. All passed, including search limits, blocked pickup retry, life reset and first firearm reports.
- Built with Emscripten on Linux and verified --current. Temporary Chromium fixture used a knife-only CPU 04 redeployed at 350 seconds, staged at (512,552) with its leader at (512,275) and pistol and rifle at (512,522) and (512,476). All 13 checks passed, including assignment conflicts, vanished and stalled caches, normal interaction, draw delay, regroup, sidearm selection, two empty guns and matching ammunition followed by reload. Test-only placements and time changes are outside the game.
- Production headless Chromium with stationary human. In the baseline (seed 1612516555), 10 of 15 active CPUs carried ammunition at 15, 30, 45 and 60 seconds. In the updated round (seed 2046697131), 14 of 15 did at 15 seconds and all 15 at 30, 45 and 60. After reload, Settings → Director logs → CPU decisions showed 15 first loaded pistols, 2.3–19.3 seconds from spawn, median 4.8 seconds.

## Outstanding

The samples used different seeds. One minute per build does not establish typical balance, squad separation or time to rearm across full rounds. Redeployment was exercised in the staged fixture. No full Mac performance test.
