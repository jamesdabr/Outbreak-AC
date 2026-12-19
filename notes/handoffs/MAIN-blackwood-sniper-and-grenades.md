# Blackwood sniper and grenade visibility

Codex, owner-directed Blackwood Solo exception. Base 595a3a97. No ticket status changes. Pre-existing .gitignore edits and four untracked question notes are outside this patch.

## Implementation status

- web/solo/checkpoint.py adds one AD-81 per shared supply destination and a grenade beyond the two approach pistols at each start. The 12 grenade pickups use the existing separate two-grenade inventory. The unused akimbo pickup type maps to sniper rifles in Blackwood only.
- source/src/sololoot.h, solohandling.h, outbreaksolo.h, solotactics.h, outbreakdirector.h and weapon.cpp integrate the existing engine sniper with normal firearm slots, pickups, ammunition, reloads, scope, CPU choices and Director data. The AD-81 uses the engine's five-round magazine, 1.95-second reload and 1.5-second shot interval. A map pickup has ten reserve rounds.
- web/solo/survivor.py and source/src/rendermodel.cpp generate and use carried, held and ground variants from the shipped sniper model. source/src/main.cpp, web/solo/index.html, controls.cfg and README.md cover slot names, scope input, empty grenade count, controls and nearby pickup cues. No new assets or dependencies outside the existing game files.

## Acceptance evidence

- PASS on Linux with Emscripten. Run python3 -B web/solo/build.py OUT, then repeat with --current. Both web/solo/checkpoint_supplies_test.py tests passed under python3 -B, including route checks for all 102 pickups. Both the Director and telemetry scenario scripts passed under Node.
- PASS on the normal build in headless Chromium. Start Blackwood and follow the starting approach. In Cedar Heights a grenade direction cue appeared at 22 units and updated with movement. The grenade slot showed zero before pickup.
- PASS in a temporary browser fixture repositioning real pickups beside the human. Confirmed four sniper and twelve grenade entities, E pickup, slot 2 with 5/10, right-click zoom, firing and sound, release, timed reload from 4/10 to 5/9 and matching ammo to 5/19. Pressing 4 while zoomed cleared scope. Holding and releasing left click primed and threw the grenade then returned to the sniper. No fixture code is shipped.

## Limitations

No full round or Mac hardware run for this patch. Grenade and sniper directions require line of sight. No changes to CPU grenade use, the permanent knife, extraction or scoring.
