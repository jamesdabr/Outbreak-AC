# Blackwood Solo CPU survival and movement

- Codex, owner-directed browser Solo exception, no ticket revision or MVP status change.
- Base 60965b08. Existing .gitignore edit and four untracked question notes left untouched.
- Source changes in source/src/outbreaksolo.h, source/src/solosurvival.h and source/src/solotactics.h.
- Browser changes in web/solo/index.html, field.js, telemetry.js and telemetry-scenarios.cjs.

## Implementation status

CPUs count visible infected within 25 units and check the nearest within 32. They conserve fire after six nearby squad shots in four seconds, with fewer than 12 rounds, or against six or more nearby infected. They coordinate fire on shared targets outside immediate danger. Personality affects range. The movement code scores eight directions against the route and crowd and checks terrain and props in one-unit increments up to three units away. It can still encounter moving obstacles or a dead end. Under pressure, followers regroup earlier and skip distant detours. Boarding takes priority.

The CPU decisions report tracks time by action, shots, revive intents, recent changes, retreat outcomes and the last sample before a down. A retreat clears after three observed seconds outside retreat with no pursuers and no infected closer than 15. A down before clearance counts as caught. Other incomplete retreats stay unresolved. Samples refresh on action changes and roughly once per second. Ammo reflects the selected gun. No new dependency or asset. The browser callback is optional and old reports remain readable.

No changes to Director policy, infected stats, supply locations, revive duration, PvP engagement ranges or seat counts. Squad roles, supply redistribution and rescue redesign remain future work.

## Acceptance evidence

- PASS on Linux with the existing Emscripten toolchain. Run python3 -B web/solo/build.py OUT then repeat with --current.
- PASS for node web/solo/telemetry-scenarios.cjs including simulated decision transitions, downs, downtime, retreat outcomes and bounded samples. The director, graphics, radio and music scenario scripts also passed.
- PASS for c++ -std=c++11 source/tests/soloextraction.cpp -o /tmp/soloextraction && /tmp/soloextraction.
- PASS in two Linux headless Chromium openings with high resolution off. Launch ./play-browser.sh, select Blackwood, start solo and leave the human stationary. Reload, open Settings → Director logs, select CPU decisions and then the complete report. Both saved all 15 CPU sections, graphics, survivor and Director details. In seed 2489779294 at 91.927 seconds, 16 players were active and 59 walkers were present. The 15 CPUs fired 268 shots. Sampled leader gaps reached at least 130 units. A second run through 24.780 seconds verified the final retreat counters after their addition.
- NOT RUN for an entire 15-minute match or on macOS. These smoke runs do not establish improved survival rates, consistent cohesion or a performance target.
