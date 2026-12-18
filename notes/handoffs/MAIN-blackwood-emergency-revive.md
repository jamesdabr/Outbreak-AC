# Blackwood Solo emergency revive

- Codex in the owner chat, owner-directed solo playtest on 9a81adeb. No ticket or phase status changes.
- Preserved local .gitignore edits and question notes.
- Changed source/src/clientgame.cpp, outbreaksolo.h, protos.h, server.cpp, server.h, serverevents.h and weapon.cpp plus web/solo/README.md.

## Acceptance evidence

Linux, Emscripten 7.0.0 and headless Chromium. Built with python3 -B web/solo/build.py /tmp/obweb/build-out. The packaged regular build started Gather with all 16 active and no emergency prompt. git diff --check passed. node web/solo/director-scenarios.cjs passed 20 scenarios and 1456 combinations.

## Implementation status

The embedded server checks the sole standing survivor on the initial intent and throughout the five-second hold. A completed emergency revive restores 30 HP with no armour and blocks attacks for three seconds. There is no damage immunity. Standard revives still restore 40 HP. Teams, inventory, extraction and timers are preserved.

## Integration and questions

The separate local Last-Survivor-drill.zip fixture marks slots 2–15 eliminated, places CPU 01 next to the player until revived, and gives it 7 loaded pistol rounds and 9 reserve. Run bash Play.command, choose Blackwood solo, release F partway through a revive, then hold F again. The first staged check confirmed cancellation and recovery but timed out waiting for an attack. On a repeat the CPU kept team 1 and 7/9 ammo, had 30 HP and 361 ms left on recovery at 15338 ms, then fired by 16275 ms after recovery expired at 15699 ms. No hit was required. The drill is excluded from the normal build. CPU-as-helper and a full Mac round were not exercised.
