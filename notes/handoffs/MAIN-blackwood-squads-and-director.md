# Blackwood Solo phases 2–7

Coordinating agent Codex with squad, supplies and pacing workers, under the owner's browser Solo exception. Base 1b359098. No MVP ticket or contract status changed. Pre-existing .gitignore changes and four question notes remain outside this patch.

## Implementation status

- Squad duties, regrouping, rescue assignments, guard positions, temporary infected preference for standing defenders and CPU gear choices live in source/src/outbreaksolo.h, solosquad.h, solotactics.h, solosurvival.h and soloinfected.h. A short lateral movement preference helps bypass groups blocking a route.
- web/solo/checkpoint.py moves supplies to shared destinations and emits their centers. No geometry changes. CPU leaders choose a destination by district and squad plan without access to the hidden exit.
- source/src/solofactions.h and solorelations.h handle willingness to engage visible opponents. The human retains control. Retaliation lasts one minute after opposing damage. The announced offer becomes a pressure point near the final exit when there are fewer remaining seats than survivors.
- source/src/server.cpp and outbreakdirector.h send damage, inventories, standing arrivals and available map pickups to the browser. web/solo/director.js assesses regional movement, resource access, squad strength, recent PvP and committed hordes. Normal patrol and reinforcement targets can vary by −3 to +2. The exit, loud gunfire and population caps keep their existing rules.
- web/solo/field.js and telemetry.js add recent sightings, first arrivals, leader gaps, rescue decisions and pacing to the existing saved reports. README.md and web/solo/README.md describe play and logs. No new dependencies or services.

## Acceptance evidence

- PASS on Linux. Run python3 -B web/solo/build.py OUT with Emscripten active, then repeat with --current.
- PASS for python3 -B web/solo/checkpoint_supplies_test.py. Two cases verified stock and map connectivity across 94 pickups.
- PASS for node web/solo/director-scenarios.cjs including observer replays and 152,096 population combinations. The telemetry-scenarios.cjs, graphics-scenarios.cjs, radio-scenarios.cjs and music-scenarios.cjs scripts also passed under Node.
- PASS for c++ -std=c++11 source/tests/solorelations.cpp -o /tmp/relations && /tmp/relations. Repeat with source/tests/soloextraction.cpp for existing reveal, defense and boarding rules.
- PASS in a temporary simulated four-person roster using the production solosquad.h. Checked roles, downed human, single rescue owner, cover, interrupted handoff, human revive, insufficient time, wait timeout and regroup.
- PASS in normal-speed Linux headless Chromium. Launch ./play-browser.sh, choose low resolution, play Blackwood, wait 31 seconds and return to the menu. Settings → Director logs → complete report included the standing roster, role samples and pacing fields. The local human stayed stationary.

- PASS in a separate test-only server build that applied one lethal opponent hit to the stationary human after spawn. The log showed 100 opposing HP lost, one assigned CPU, two covering and CPU 04 completing the revive at 0:06 for 40 HP. Damage injection is absent from the shipped build.
- A 50 ms accelerated harness hit its 200-second wall-clock timeout. A second harness ran the embedded server in 170 ms steps with sparse rendering. The first completed match, seed 1130202542, logged all four teams reaching shared destinations, 2,167 opposing damage and one revive. The last player repeatedly retreated from a group and nobody boarded. This prompted the lateral escape change. A temporary asset unpacker also missed a rifle attachment in this harness because it read one scientific-notation byte offset incorrectly. The production pack contained the correct model. The corrected accelerated harness matched all 1,615 production asset entries and the complete data file byte for byte.

- PASS for a temporary movement fixture with six infected on the route. Tested lateral movement, losing sight briefly, an obstructed side, close danger and route resumption. The production build and 31-second browser smoke check passed again after the change.
- The final accelerated browser match reached Results at 900,000 ms. Seed 1740354595 produced 2,101 opponent damage, 978 infected damage, zero revives and 0/7 extracted. Every squad visited a shared destination. Nine players were standing at 610,810 ms and one at 713,660 ms. Defense had 40,510 ms remaining when time expired. The test used a stationary human, modified frame timing and sparse rendering. These are integration checks and balance signals, not estimates of player success rates or FPS.

## Integration and limitations

Inventory includes stowed firearms. Regional stock counts spawned map guns, health and armour by proximity within 80 units. It does not measure route cost or count discarded guns. Sightings show willingness to fight, which may not result in a shot. A squad reaching a hub does not guarantee a successful pickup. Scoring and changes to the seat formula are outside this work.
