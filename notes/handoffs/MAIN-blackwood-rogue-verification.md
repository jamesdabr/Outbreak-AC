# Blackwood Solo Rogue verification and build identification

- Worker — Codex, coordinating chat. Owner requested the gameplay review's P0 under the standing Solo override. No MVP contract, engine rules or ticket changes.
- Base — 1825928a. Existing .gitignore changes and unrelated question notes excluded.
- Files — web/solo/{README.md,build.py,field.js,index.html,serve.py,solo_version.py,telemetry.js,telemetry-scenarios.cjs} and this handoff.

## Implemented

The cached game script carries the build revision and a 12-digit hexadecimal fingerprint of its WebAssembly. The local server stamps the browser scripts separately. Each saved match retains both identifiers across reloads and reports them in all sections. Older history explicitly lacks a build. Crash downloads include available identifiers. Shooter histories record friendly downs and clears. Death evidence in Round review is independent of server warning and Rogue events.

## Verification

- Linux, Emscripten 7.0.0, software-rendered headless Chromium. Built with python3 -B web/solo/build.py /tmp/obweb/build-out and verified --current. The unmodified game launched with 16 survivors. Saved a round, reloaded, changed the active web identifier and verified every report section kept the original values. A copied entry without build metadata showed Build · not recorded. Checked the engine fingerprint against game.wasm.
- Ran all web/solo/*scenarios.cjs with Node. The new telemetry scenario replays the friendly events and checks that a second death alone cannot fabricate a Rogue declaration.
- Temporary staged browser fixture used serverdamage and updatelives with controlled timestamps and refreshed survivor positions. Down CPU 12 at 4:52, revive via CPU 04 at 4:58, down 12, 08 and 04 at 5:01, 5:08 and 5:09. Walker finishes on 12 at 5:15 and 08 at 5:21 yield one warning then independent affiliation with one life. Next update retires the remaining Red squad. A separate rival execution clears the recorded down without charging its original teammate. Eight checks passed. The first fixture attempt skipped position refresh during clock jumps and failed its revive assertion. The corrected fixture supplied fresh positions as required by canassist.

## Unresolved

The original 14:34 UTC match with seed 1384791697 lacks build data. The missing declaration did not recur in the staged current engine. No full match replay, physical Mac test or change to friendly-fire rules. For a live check use ./play-browser.sh and compare the saved friendly death causes against the server warnings in Settings → Director logs.
