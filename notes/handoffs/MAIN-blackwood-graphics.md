# Blackwood graphics and performance diagnostics

- Lead /root, owner-directed Solo work under the standing ticket override, base 3beafd8f. No gameplay, team, AI, map or multiplayer changes.
- Source changes in main.cpp, rendercubes.cpp, rendergl.cpp, rendermodel.cpp, solorender.h, worldocull.cpp and worldrender.cpp. Browser changes in web/solo include graphics.js, graphics-scenarios.cjs, field.js, index.html, serve.py and README.md. The containing commit records the patch. Existing .gitignore edits and four unrelated question notes remain separate.

## Acceptance evidence

- PASS with Emscripten 7.0.0 on Linux. Built with python3 -B web/solo/build.py and an external output directory, then checked --current. Ran node web/solo/graphics-scenarios.cjs and the telemetry, radio, music and Director scenario suites.
- PASS with temporary fixed-camera instrumentation in headless Chromium using software WebGL. At Highway Gate (512,572, floor+7, yaw 0) and Cedar Heights (144,144, floor+7, yaw 148), sampled level, -48 and -75 degrees. Intercepted drawArrays and drawElements for the same 1088×612 walkthrough views before and after batching and culling. Highway Gate calls per frame fell from 4953/5883/6113 to 252/50/26. Cedar Heights fell from 4979/4625/4754 to 217/65/19. Counts vary slightly with HUD updates. Compared all six image pairs. No missing terrain or props observed. Animated character and rotating item pixels differed.
- PASS on the production renderer with browser input. Confirmed 1280×720 backing pixels through a resize, 960×540 with High resolution off, pointer lock, moving the view from level to -63°, live meter, saved Graphics performance section, and inclusion in the complete report after reloading. Reproduce with ./play-browser.sh and the sequence in web/solo/README.md.

The final 1280×720 headless Solo sample covered 318 frame intervals over about 21 seconds, with 14.8 FPS overall, p95 of 164 ms and 5.3% within 17 ms. Mean terrain/sky CPU time was 6.0 ms level and 0.9 ms at 45° down or steeper. The largest recorded interval at 0:06 was 210.4 ms, led by simulation/audio. Before preloading, a separate run recorded 1375.3 ms at 0:06, including 1243.5 ms on characters. These were different rounds, so they illustrate the diagnosis rather than a controlled FPS comparison.

## Implementation status

Blackwood uses bounded terrain batches with degenerate joins, conservative clip-plane rejection and reuse of unchanged visibility rays. It defers the unused native radar pass, caches the browser radar map, respects the selected render resolution and preloads infected models before play. Timings cover CPU work and visible frame intervals. Model proximity is an estimate. Repeated high load can include browser and driver delays.

## Integration and questions

No runtime dependencies added. The optional FPS meter works in Blackwood Solo and walkthroughs. Saved graphics diagnostics use the existing Solo history. The scripted benchmark and mouse input were temporary test controls. No direct GPU timing, physical Mac test or full fifteen-minute benchmark. Sustained 60 FPS is unverified and was not reached in the VM.
