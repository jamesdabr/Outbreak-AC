# Blackwood Solo Rogue status and Brute attacks

- Worker — Codex, coordinating chat
- Scope — Owner-approved browser Solo iteration under the standing override. No MVP or ticket revisions.
- Base — 22b00e4a. Existing .gitignore edits and four unrelated question notes excluded.
- Files — source/src/{clientgame.cpp,outbreakdirector.h,outbreaksolo.h,protos.h,renderhud.cpp,rendermodel.cpp,server.cpp,serverevents.h,solofactions.h,soloinfected.h,sololives.h,solosquad.h,solosurvival.h,solotactics.h}, web/solo/{README.md,brute.py,combat.js,combat-scenarios.cjs,field.js,index.html,radio.js,radio-scenarios.cjs,radio/betrayal.ogg,radio/rogue.ogg,telemetry.js,telemetry-scenarios.cjs} and this note.
- Reference — commit containing this handoff.

## Implementation status

Friendly downs remember the attacker until recovery or death. Infected finishes, wipes and bleeding out count toward two friendly deaths. A rival execution is attributed to the rival. CPU shots can intercept a friendly in the firing line. Rogue players have a unique affiliation in Solo, retain their underlying engine spawn slot, lose squad assistance and tracking, and retain normal loot and extraction access. Director seat calculation counts each independent survivor separately when it locks. Two new synthetic Command calls use the existing radio player.

Regular Brutes use the brace, charge and recovery clips and a new two-handed ground slam. Nearby players hear synthesized footsteps, warning and impact cues. The windup locks the charge direction. Impacts use current victim positions and line of sight. No health or population changes.

## Acceptance evidence

Linux x86_64 VM, Emscripten 7.0.0, headless Chromium with software rendering.

- PASS — Run python3 -B web/solo/build.py /tmp/obweb/build-out and repeat with --current. The unmodified build launched Blackwood with 16 survivors and 16 Walkers and saved a Director report.
- PASS — Run each web/solo/*scenarios.cjs with Node. Radio, feed, delayed friendly deaths, independent extraction credit, scoring, graphics and Director checks passed. Compile each source/tests/solo*.cpp with g++ -std=c++11 and run it. Relations and extraction passed.
- PASS — Temporary instrumented browser fixture at /tmp/obweb/rstage with results in /tmp/obweb/rverified-final.out. Forced a human friendly down and revive, then a Walker finish and bleed-out. Repeated two deaths for a CPU. Verified separate affiliations, hostility, unchanged reputation, permanent CPU elimination, rival finish attribution and independent boarding. The test advanced the match clock and opened boarding. A second run stayed in Gather and showed gray clothing, the Rogue label, one life and no squad rows or map pins.
- PASS — Placed a Brute at (512,552) with two targets at (512,564) and (514,564). Checked 28 damage each, knockback, lateral evasion, and stagger against the roadblock at (490,474). At four units the slam dealt damage at 700 ms and none at 699 ms. Checked all 24 generated slam frames for floor contact.
- NOT RUN — Full-round balance, macOS playtest or listening test on speakers. The fixtures use forced damage, positions and timing and are excluded from the released build.

## Integration and questions

Launch ./play-browser.sh and choose Blackwood. Down a teammate and revive them, then let two friendly downs end in death. Check the warning, Rogue broadcast, gray appearance, squad HUD and Director report. Approach a Brute, sidestep on the roar, then try backing away during the raised-fist windup. No new runtime dependencies or packet layout changes.

A visual issue remains. Thin red translucent streaks were visible after simultaneous forced casualties and remained 3.6 seconds later with further CPU shots disabled. See /tmp/obweb/gray.png on the test VM. The cause is unconfirmed.
