# Blackwood Solo character rendering

- Worker — Codex, coordinating chat
- Ticket and phase — Direct owner request under the standing Solo override. No MVP contract or ticket status changes.
- Base — b3412b9a. Existing .gitignore edits and four untracked question notes were excluded.
- Changes — source/src/{main.cpp,outbreaksolo.h,rendergl.cpp,solorender.h} and web/solo/{farmhand.py,field.js,graphics.js,graphics-scenarios.cjs,infected_detail_test.py,README.md}, plus this handoff.
- Patch — the commit containing this note.

## Acceptance evidence

Linux x86_64 DO-Regular VM, Emscripten 7.0.0, headless Chromium 158 with software rendering at 960 × 540.

- PASS — Run `python3 -B web/solo/build.py /tmp/obweb/build-out` in the Emscripten environment, then repeat with `--current`. All 60 existing packaged files under packages/models/outbreak matched the previous build byte for byte. Generated detail meshes and configs add 18,426,414 bytes to game.data.
- PASS — `python3 -B web/solo/infected_detail_test.py` checked all ten variants, triangle budgets, indices, skin references, UVs and animation layouts. Run `for f in web/solo/*scenarios.cjs; do node "$f" || exit 1; done` for the five passing browser scenario suites.
- PASS — In the regular build, enable the FPS meter, turn off high resolution, start Solo, wait for the first wave and reload. The smoke run reached 16 players and 16 walkers. Settings → Director logs → Graphics performance retained the aim ray and submitted detail counts.

## Implementation status

Implemented distance-based infected meshes and shared looping poses in browser Solo. The visible world position and facing still update independently of pose sampling. No simulation, population, survivor, combat or Director rules changed. The existing vertex cache can reuse equal poses within a model and clip. There is no new cache allocator.

A temporary test build replaced only the rendered crowd and fixed the camera at (512,572,25), yaw and pitch zero. For actor i from 0 through 71 use row floor(i/8), depth 14 + 14 × row, lateral offset ((i mod 8) − 3.5) × depth × 0.135, eye height relative to camera 2 − 0.3 × row, yaw 180, run clip and variant (floor(i/3) + i) mod 6. Compare four blocks of 30 frames at full, adaptive, adaptive and full detail. Discard the first five and last frame per block. Time the character pass from the end of the aim ray through the model batch. This synthetic crowd is absent from the shipped build.

The initial full-detail override measured 84.3 ms versus 21.1 ms for the median character pass. After excluding unused predator meshes from the package, repeating the comparison using the scoped flag only during infected drawing measured 64.3 ms versus 22.0 ms. Median whole-frame intervals in the second run were 117.4 ms versus 73.7 ms. Each comparison used 48 retained frames per condition. Both runs submitted 72 walkers, split 8/16/28/20 at adaptive detail. Separate 30-frame blocks forced attacks, Apex, collapses and other predators. The first three submitted all 72 at full detail and the other predators split 24/28/20/0. These timings include driver waits and vary with VM load.

## Integration and questions

The internal graphics callback appends an aim timestamp and four submission counts. No new runtime dependencies. The original full-resolution assets and skins remain in use. A full extraction round on the owner's Mac and sustained 60 FPS remain unverified. Use the same resolution as the previous match and compare the character timing, visible mix, frame intervals and slowest samples on approach to extraction.
