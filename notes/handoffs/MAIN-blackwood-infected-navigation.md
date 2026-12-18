# Blackwood infected obstacle avoidance

- Codex, owner-directed browser Solo follow-up to ee3fac71. No contract or ticket changes.
- Changed source/src/soloinfected.h and web/solo/README.md. Preserved the existing .gitignore edits and four question notes.

## Implementation status

On blocked movement, infected search up to 160 reachable positions within 14 steps using engine collision checks. They keep the corners across perception updates and check each movement step again. Failed searches fall back to map routing. The search has a 240 ms retry interval. All speeds respect the remaining distance to each corner. Combat rules and the map are unchanged.

## Acceptance evidence

- PASS with the Linux Emscripten production build and python3 -B web/solo/build.py /tmp/obweb/build-out --current.

- PASS in a temporary instrumented Chromium build on Linux. Place a Walker at (492,463) and a stationary survivor at (508,463) on either side of the Blackwood lamp. Run moveinfected in 16 ms steps for up to 10 simulated seconds. Previously it stopped at (498.99,463). Now it moves two units sideways and comes within three units in 3.04 seconds.
- PASS in 10 controlled cases with clear endpoints. These included straight and diagonal approaches, wounded Walkers, a Stalker, an Apex and a freight shed crate at (688,457). Movement updates ranged from 16 to 250 ms. The Apex came within seven units, all others within three. Feet stayed at ground level. Open ground from (504,456) to (520,456) took 2.528 seconds before and after. Two earlier fixture endpoints overlapped walls and were moved to clear ground for the final run.
- PASS with node web/solo/director-scenarios.cjs and node web/solo/music-scenarios.cjs.

## Integration and questions

Run ./play-browser.sh and lure a Walker across the road lamps at the military checkpoint, then around a crate in the freight shed. The temporary test harness moved one infected at a time and does not ship. A full horde round on macOS remains untested. No new assets, dependencies or wire changes.
