# Blackwood solo survival playtest

- Worker — Codex, owner-directed browser solo work under the standing ticket override
- Revision — No phase release or acceptance. P3 0.1 and product, parameters and interface drafts 0.2 remain unchanged.
- Base — c5c46c9a with the separate HUD changes in MAIN-browser-solo-hud.md. The unrelated .gitignore and three local question notes were preserved.
- Implementation files — source/src/{clients2c.cpp,entities.cpp,outbreakdirector.h,outbreaksolo.h,rendermodel.cpp,server.cpp,serverevents.h,soloinfected.h,sololoot.h,weapon.cpp}, web/solo/{checkpoint.py,controls.cfg,director.js,director-scenarios.cjs,farmhand.py,index.html,README.md}. Local package and capture under ignored app_notes/playtest.

## Implementation

Blackwood Play solo now runs the rule-based Director and commits validated orders in the embedded server. The connected graph supplies candidates, with visibility, distance, body clearance and route checks. The pool supports 12 Walkers plus one concurrent special. The server independently enforces a single Apex per match. Actors receive an initial location and use their own perception afterward. A quiet opening can request two Walkers per occupied district after six seconds. These are playtest values.

Infected can damage players and CPUs through the existing armour, downing, revival and elimination rules. The six Walker models have a new swipe clip. Regular special attacks use simplified windups, ranges and damage. The longer preview ability chains remain separate. CPUs seek pickups during Gather and can attack infected. Blackwood survivors start with a knife. Supply pickups provide loaded firearms, ammunition, immediate healing and armour. The original pickup respawn timers still apply.

## Verification

- PASS — Linux, Emscripten 7.0.0 and headless Chromium. Launch ./play-browser.sh, choose Blackwood and Play solo. The 15-minute round started with a knife, 100 health and zero armour. Walk forward from the Motor Works start to collect a pistol with 10 loaded and 10 reserve. In one run the Director accepted eight opening Walker orders, later reaching 12. Two Walkers closed to melee range and reduced the stationary player's health from 100 to 86 and eventually to the downed state with 60 seconds to bleed out. Other actors took weapon damage and were removed during CPU combat. A second stationary run also reached the downed state.
- PASS — Generated navigation checks passed for the added supply anchors. The build produced a connected graph of 16,659 nodes. The local archive passed ZIP validation and launched from an extracted directory with bash Play.command. Weapon keys 3 and 1 switched from pistol to knife and back in the extracted copy.
- PASS — node web/solo/director-scenarios.cjs ran 20 named scenarios, 1,456 cap combinations and live-policy assertions. These are simulated inputs, including special selection. git diff --check passed.
- NOT RUN — Full 15-minute live match, macOS hardware, every special in a live round, and end-to-end healing, vest pickup, revival and extraction in this build. CPU and infected routing can still snag on geometry. Population and damage settings need playtesting.

## Integration

No external dependency or public network protocol change. The browser-local Director and embedded server exchange actor inventory, candidate nodes, orders and acknowledgments. The local archive includes the normal build with the stock 15-minute duration. The generated archive stays local. See the repository README for launch instructions.
