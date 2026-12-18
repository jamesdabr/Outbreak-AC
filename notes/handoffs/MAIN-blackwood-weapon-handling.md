# Blackwood Solo weapon handling and survivor actions

- Codex, owner-directed browser solo follow-up to 1de6ff56. No contract, ticket or phase status changes.
- Pre-existing .gitignore and question notes excluded.
- Source changes in source/src/{entities.cpp,main.cpp,md2.h,outbreaksolo.h,rendermodel.cpp,server.cpp,serverevents.h,solohandling.h,sololoot.h,weapon.cpp}. Browser changes in web/solo/{build.py,controls.cfg,index.html,survivor.py,README.md} and README.md.

## Implementation status

The local embedded server owns two firearm slots, the permanent knife, timed draws and reloads, and loose firearms. Each slot stores its own magazine and reserve when holstered. The engine tracks the equipped magazine. Reload and switch actions block firing. A switch interrupts reloading. CPU decisions use the same inventory and timers. No network messages or new dependencies.

The solo build generates four synchronized action clips and carried and ground weapon variants in its temporary pack. The source MD2s are unchanged. The player and CPUs use the same poses. Existing asset terms apply.

## Acceptance evidence

- Linux, Emscripten 7.0.0, headless Chromium. Built using web/solo/build.py and verified --current. git diff --check passed. node web/solo/director-scenarios.cjs passed 20 scenarios and 1456 population combinations.
- Regular Blackwood match. Approach the first pistol, stop at the E prompt, press E and then 1. The knife stayed equipped until selection and the pistol showed 10 / 10.
- Separate temporary map with pistol, rifle and pistol placed 1, 2 and 3 units north of spawn. Final staged and regular game.wasm hashes matched. Used E twice, wheel and number keys, fired the rifle, pressed R and saw 18 / 20 during the reload and 20 / 18 after completion. G showed a dropped rifle with 20 / 18. E stowed it again. Checked the back and hip positions visually.
- Staged action checks during development. Switching to knife mid-reload kept the pistol at 9 / 10. Completing R gave 10 / 9. Releasing E early retained the rifle. A full hold left two pistols and a dropped rifle. In the separate emergency fixture, holding F displayed the kneeling helper and revived the downed CPU, which later fired. These fixtures are excluded from regular gameplay.

## Integration and limitations

Run ./play-browser.sh and select Blackwood, Play solo. The rebuild runs automatically. No full Mac round or automated visual check of every animation frame. These are full-body clips, so walking during an action can show foot sliding. The two slots may hold the same type. Hold E for 750 ms to swap. The oldest of 96 dropped guns is retired on overflow. Medicine and armour remain touch pickups.
