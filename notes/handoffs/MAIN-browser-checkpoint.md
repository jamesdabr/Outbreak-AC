# Military checkpoint browser playtest

- Worker — Codex in the owner chat
- Scope — Owner extended the ticket override to the military checkpoint, generator, browser solo integration and local launch. T006 revision 0.2 remains draft. No phase status change.
- Base — 3a1d381a. Three unrelated pre-existing untracked question files were preserved.
- Files — source/src/{browser_map_profile.h,clientgame.cpp,main.cpp,outbreaklayout.h,outbreaksolo.h,server.cpp}, web/solo/{README.md,build.py,checkpoint.py,checkpoint.svg,controls.cfg,index.html,serve.py}, notes/questions/MAIN-Codex-checkpoint.md and this handoff.
- Reference — Source commit containing this handoff.

## Acceptance evidence

- PASS — Linux x86_64, Emscripten 7.0.0 and headless Chromium. Launch with `./play-browser.sh --no-open`, open the printed loopback URL and choose Blackwood · Checkpoint A. The plan loads. Play solo showed the Gather countdown and 15 CPUs across four squads. Repeat with Desert Village to verify the original profile.
- PASS — Walk through the map without CPUs. Capture the mouse and hold W from the highway until the yellow square. Browser diagnostics showed movement from (512,572) to (512,458) on blackwood_checkpoint without runtime errors.
- PASS — Separate temporary build using `EMCC_CFLAGS=-DOUTBREAK_TEST_PHASE_MS=12000 python3 -B web/solo/build.py "$fresh_directory"` with the SDK active, then `python3 -B web/solo/serve.py "$fresh_directory" --no-open`. In walkthrough, move onto the pad during Gather and stay there. Make the run showed extraction closed, Attempt to exit extracted the player and results showed YOU WIN with one winner. This ran before the final side roadblock clip adjustment. The normal launcher uses five-minute phases.
- NOT RUN — Full 15-minute match, macOS, multiplayer, detailed CPU balance, navigation and performance testing. Headless WebGL logged performance warnings.

## Implementation status

The native 1,024-square map has one playable 160 × 176 site with an extraction pad, two enterable buildings, two flank trails, highway, four squad starts, supplies, lighting and cover. Vehicles are static geometry. Towers are scenery. The remaining world is closed. Future extraction sites and the full town are outside this slice. CPU behavior uses the existing controller with a 509-node graph. Actual CPU traversal of every route remains unverified.

## Integration and questions

The generator emits local CGZ, CFG, procedural textures, C++ layout constants and routes. The browser-local route format now prefixes both graphs with the node count. No changes to network packets or new external dependencies. The site plan is illustrative. Stock media stays in the local build under its existing terms. The owner's explicit reply resolved the implementation question.
