# Blackwood Solo grenades

- Codex, owner-directed browser Solo follow-up to 7cb79951. No ticket or contract changes.
- Preserved unrelated .gitignore edits and four existing question notes.
- Changed source/src/{entities.cpp,main.cpp,outbreaksolo.h,physics.cpp,rendermodel.cpp,server.cpp,solohandling.h,soloinfected.h,sololoot.h,weapon.cpp} and web/solo/{README.md,checkpoint.py,controls.cfg,gunfire.js,index.html,serve.py,survivor.py}.

## Implementation status

The human player can take two grenades separately from either firearm and the knife. Input edges prime and release the engine projectile. The embedded Solo server resolves one blast at the projectile position, using the existing 200 base damage and 10-unit radius with falloff and a cover check. It can damage any standing survivor and live infected. Idle infected within 96 units investigate the sound. The Director receives a noise event where the grenade explodes. No new dependency, asset license, multiplayer message or native control changes.

## Acceptance evidence

- PASS in a temporary instrumented Chromium build on Linux. Moved all four map pickups to the local spawn, equipped a pistol with 13/33 and a second rifle, and placed a 54 HP Walker at each explosion. The fixture does not ship.
- Three E presses consumed two pickups and left two on the map. Key 4 selected grenades. Mouse down displayed the countdown and consumed one. Mouse up threw it and restored the pistol with 13/33. The blast at game clock 15406 ms matched the fuse deadline and killed the Walker 39 horizontal units from the thrower. Pull, throw and blast sound callbacks fired.
- Wheel down from pistol selected the last grenade. Holding through the deadline produced a blast at the player on the next sampled frame, downed the survivor and removed the empty slot. No second throw callback occurred.
- PASS with the Linux Emscripten production build and build.py --current. Checked the packed control binding and all five player and held-weapon MD2s for 323 frames and the 25-frame priming channel starting at frame 298.
- PASS with node web/solo/director-scenarios.cjs and node web/solo/music-scenarios.cjs.

## Integration and questions

Run ./play-browser.sh and choose Blackwood Solo. Take grenades with E on the checkpoint road at (508,462) and (516,552) or in the freight shed at (688,450) and (720,450). Equip with 4 or wheel, hold left click and release before three seconds. CPUs do not use grenades. Full-round balance, teammate damage, cover and macOS playback were not independently playtested. The input fixture preceded the final third-person pose bake.
