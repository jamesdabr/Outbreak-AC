# Stalker encounter

- Worker — Codex, direct owner request under the browser character preview override
- Ticket and phase — Local prototype only. No P4 acceptance, T011 completion or contract changes.
- Base — 68f794d6. Preserved the unrelated .gitignore change and three untracked question notes.
- Patch — Commit containing this handoff
- Files — Browser selection, local movement, combat and drawing in source/src/{browser_map_profile.h,main.cpp,clientgame.cpp,outbreaksolo.h,stalker.h,weapon.cpp,rendergl.cpp,rendermodel.cpp}. Local asset pipeline, menu and instructions in web/solo/{build.py,checkpoint.py,index.html,farmhand.py,stalker.py,stalker.png,README.md}. This note and the two in-engine captures linked below.

## Implementation status

The Stalker has an original front/back atlas generated from the project Farmhand layout, a separate four-limbed pose generator, and seven clips on the shared MD3 topology. A single preview actor tracks the local player with sight and three seconds of memory. It commits its direction as it coils, leaps and pins on contact, or staggers after missing. A gun hit interrupts it. Three hits defeat it. All numbers are temporary preview settings.

The pin blocks movement, with four E taps or a 4.5-second safety release. Survivor health is unchanged. The hit check uses a body cylinder, not individual limb hitboxes. No teammate rescue, isolated-player selection, strategic cover selection, Director, networking, regular match spawns or new dependencies. No simulated remote players.

## Acceptance evidence and integration

Run `./play-browser.sh` and choose Blackwood. Under Walkthrough start select a view, click **Walk through the map without CPUs** and click the canvas.

- PASS on Linux x86_64 with Emscripten and headless Chromium. [Three angles](MAIN-stalker-angles.png) shows the side, front and rear poses.
- PASS for the packed MD3. Rebuilding with `web.solo.farmhand.mesh('stalker')` produced the 2,255,384-byte model present in game.data. Checked 168 frames, 1,636 vertices, 2,824 triangles, valid UVs and triangle indices. Also checked that all six existing Walker models and skins were present.
- PASS in Pounce encounter. Stand still through the warning, then hold W during the [pin](MAIN-stalker-pin.png). The player stayed at (176, 838, 4.5). Tap E four times to escape, then fire at the torso until the defeat message.
- PASS for the dodge. Before the first click the hunt had not started. Holding D at the crouch cue produced hunt, coil, leap and recovery with no pin and no browser runtime errors.
- NOT RUN on macOS, in multiplayer or in a full round. No performance claim.
