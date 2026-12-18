# Blackwood Solo wounded Walkers

- Codex, owner-directed browser solo follow-up to 8ed345e4. No contract or ticket changes.
- Preserved the existing .gitignore edits and four untracked question notes.
- Changed source/src/soloinfected.h, web/solo/farmhand.py and web/solo/README.md.

## Implementation status

All six Walker variants select a pursuit cycle from current HP. A fresh Walker moves at 5.2 units per second. Wounds increase that to 8.32 at 19–53 HP and 10.4 at 1–18 HP. Faster clips use the Walker model's pain and jump channels at 38.4 and 48 frames per second, with a forward hip rotation and greater arm swing. Idle, attack and collapse timing, damage, health and Predator movement are unchanged. Wounded Walkers stop at short waypoints even on slow frames.

## Acceptance evidence

- PASS on Linux with Emscripten and headless Chromium. A temporary embedded-server fixture sent pistol, rifle and knife hits through hitinfected and measured movement across 100 ms. Pistol health went 54 → 36 → 18 → 0 and travel was 0.520 → 0.832 → 1.040 → 0 units. Rifle hits left 32 and 10 HP. One knife hit left 4 HP and triggered 1.040 units of travel. At 4 HP the Stalker traveled 1.2 units and the other Predators traveled 0.7. At 250 ms a critical Walker stopped at a waypoint 0.6 units away.
- PASS inspecting the generated game.data. All six models had 192 frames. Compared the 24 phases of each pursuit clip for matching boot vertices and increasing upper-body forward displacement.
- PASS via node web/solo/director-scenarios.cjs, 20 scenarios and 8,976 population combinations.

## Integration and questions

Run ./play-browser.sh and start a regular Blackwood Solo match. Land one pistol shot on an untouched Walker, watch its approach, then hit it again. The third hit kills it. The temporary fixture is outside the shipping build. No full real-time round or macOS performance test was run.
