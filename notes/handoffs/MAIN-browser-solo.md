# Browser solo handoff

- Worker — Codex, direct owner request
- Scope — Owner explicitly extended the ticket override to the browser menu, mode 22 build, launcher and CPUs. No phase or ticket status changes.
- Base — 2935a35a. Three existing untracked MAIN-Codex question notes left untouched.
- Files — README.md, play-browser.sh, web/solo/{README.md,build.py,controls.cfg,index.html,serve.py}, source/src/{browser_map_profile.h,clientgame.cpp,main.cpp,outbreaksolo.h,rendergl.cpp,renderhud.cpp,rendertext.cpp,server.cpp,vertmodel.h}.
- Patch — Source commit containing this handoff.

## Acceptance evidence

- PASS — Linux x86_64, Emscripten 7.0.0, headless Chromium. Run `./play-browser.sh --no-open` with the SDK activated, open the printed URL, select Play solo and click the canvas. The launcher served the menu and WebAssembly bundle on loopback. The round displayed Gather at 14:58.
- PASS — Hold W, then Tab. The player moved from (86,86,6.5) to approximately (99,99,6.7). Red showed You and CPUs 04, 08, 12. Blue, Green and Gold each showed four CPUs. Browser diagnostics reported ac_desert, mouse lock and no runtime errors after 118 rendered frames.
- NOT RUN — macOS, automatic SDK bootstrap on a clean Mac, full 15-minute match, end-to-end revival and extraction, multiplayer regression and balance testing.

## Implementation status

The browser runs the engine and local server together. CPU movement uses map waypoints and player physics. Decisions and hit probability are simulated. Combat events, life timers and round outcomes use mode 22 server logic. Navigation can stall. Audio is disabled.

## Integration and questions

The solo compile flag isolates the embedded CPU controller and browser HUD callbacks. No wire changes. The launcher caches Emscripten, builds the existing assets locally and serves the game on loopback. No generated game bundle is committed. The Blackwood network prototype is separate.
