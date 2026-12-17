# Browser solo HUD

- Worker — Codex, owner-requested browser solo work under the standing ticket override. No ticket or phase status change.
- Context — Contract, parameters and interfaces 0.2 draft. P3 core loop 0.1 draft.
- Base — c5c46c9a. Preserved the unrelated .gitignore edit and three untracked question notes.
- Files — source/src/clientgame.cpp, source/src/main.cpp, source/src/server.cpp, web/solo/controls.cfg, web/solo/index.html, web/solo/README.md and this handoff.

## Implementation

The browser solo HUD reads local health, armour, selected weapon, ammunition and the embedded server's squad health and life status. It projects only the revealed exit and shows horizontal distance in engine units. The stock minimap and equipment icons are hidden. The manual roster, world map, assist messages and round results remain available. Changes to C++ are scoped to browser solo. No gameplay parameters, wire formats, dependencies or assets changed.

## Verification

- PASS — Linux, Emscripten 7.0.0, headless Chromium via Playwright, 1280 × 720. Run ./play-browser.sh --no-open, open the printed address, choose Blackwood and Play solo. The Gather clock read 14:56. CPU 04, CPU 08 and CPU 12 matched the Red roster. Rifle fire reduced the magazine from 20 to 17 with 40 in reserve. Tab and M opened their overlays.
- PASS — Separate test build using OUTBREAK_TEST_PHASE_MS=10000. In the Highway Gate walkthrough the exit was hidden during Gather, appeared at 116 units in Make the run, stayed visible during Attempt to exit and disappeared at the zero-winner result. Use a distinct output directory and recompile clientgame.cpp and server.cpp when changing this flag. The regular launcher cache was rebuilt with the default timing and checked separately.
- PASS — git diff --check and the normal build's --current check.
- NOT RUN — Full 15-minute round, Mac hardware, live revive and successful extraction. No simulated player statistics or placeholder inventory are part of the HUD.
