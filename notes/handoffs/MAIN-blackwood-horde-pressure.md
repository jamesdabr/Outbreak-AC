# Blackwood Solo horde pressure

- Coordinating agent Codex, owner-directed browser Solo work on top of `2c34340e`. The owner selected all six changes with the existing 384 common limit. The standing Solo ticket exception applies. No MVP phase, ticket, multiplayer contract or shared protocol was released or changed.
- Engine changes are in `source/src/outbreakdirector.h`, `outbreaksolo.h`, `soloinfected.h`, `solopressure.h`, `solomissions.h` and `solosurvival.h`.
- Browser changes are in `web/solo/director.js`, `field.js`, `telemetry.js`, `README.md` and the director, finale, horde and infected scenario files.
- Left the existing root documentation, ignore rules, launcher, packaging, deployment, build, server, supply tests and unrelated notes alone. Used the tracked Solo build and server scripts from the base with the revised engine and browser sources. No new runtime dependencies or assets.

## Implementation status

1. The server samples the Blackwood navigation graph for short routes to survivors. Threats, inbound wave members, redirectable idle actors and the global population are separate counts. Stalled actors do not count as closing.
2. A wave reserves a reachable escape lane. The other approaches aim for 60%, 25% and 15% of accepted common assignments. Hidden placement, route, clearance and spawn budgets take precedence. Existing infected and independent encounters can still enter an escape lane.
3. The Director gives a location once. Infected use local sightings, sounds and limited memory. Some lead a visible runner. Losing sight and using the siren still work.
4. Local shot volume and time firing drive escalation. The thresholds are 5, 10, 20 and 30 seconds. Quiet and leaving the fight reduce pressure. Overruns target 70–100 and the final defense targets 50–80. No damage or health adjustments. The ceiling remains 384 common plus the existing three Predator slots.
5. Overwhelmed CPUs seek a reachable point 35–60 units away, commit for eight seconds or ten when last standing, and regroup for up to four seconds. They can fire while withdrawing and defer discretionary loot, flanks and unsafe rescues. Boarding overrides withdrawal.
6. Saved reports include first approach, peak within 15, displacement, CPU retreat decisions, maximum movement, possible PvP interruptions, pursuit, rounds fired and clean escapes. CPU decisions are observed. Movement and interruption are estimates. A wave assignment is an accepted spawn or redirect, not every nearby infected.

## Acceptance evidence

Verified on Linux x86_64 with Emscripten 7.0.0 and headless Chromium. No hardware performance claim.

- PASS all seven standalone Solo C++ tests and all ten JavaScript scenario files. Run from the repository root.

```sh
set -e
out=$(mktemp -d)
for f in source/tests/solo*.cpp; do
    g++ -std=c++11 "$f" -o "$out/check"
    "$out/check"
done
for f in web/solo/*scenarios.cjs; do node "$f"; done
```

- PASS 2,377,760 simulated population combinations. The new horde scenarios include a 12/5/3 split across two scans with a partial acceptance, a blocked escape, short and obstructed redirects, a full pool, sustained and interrupted fire, relocation and measurable retreats. The finale scenarios check all three defense situations and boarding.
- PASS 22 staged checks in a temporary instrumented browser build. At Blackwood (512,552), trigger 33 shots and inspect the accepted wave and escape mask. Redirect a Walker at (512,540), move the target two units, then break sight. Check hearing, siren priority and the exclusion of a stalled actor. Place six Walkers 10–15 units north of an armed CPU, remove them after the first decision, then advance real movement in 10 ms steps. The CPU fired in motion, moved at least 35 units, continued withdrawing, regrouped and resumed its objective. With no standing teammate, two pursuers triggered the ten-second withdrawal. Instrumentation was temporary and is absent from the game.
- PASS two normal openings with a stationary human and 15 CPUs. Reproduce with `./play-browser.sh`, select Blackwood, play for at least 90 seconds, return to the menu and open Settings → Director logs → Round review. Inspect HORDES and compare Director decisions with CPU decisions. The runs use random seeds, so totals will vary.
- The final opening reached 90.8 seconds and peaked at 115 common infected. Five waves had 27 accepted assignments. Three waves registered an approach, eight survivor displacements and six associated CPU withdrawals across those waves. The largest wave reached eight infected within 15 units. No assignments hit a survivor and no PvP break was observed before stopping. The last two waves had no recorded approach by then. No new assignment used the reserved escape lane.

## Limits and integration

- No complete 15-minute human playthrough or Mac frame-rate test. The short samples support displacement as a measurable outcome. They cannot establish the final difficulty, full-round damage rate or endgame balance.
- The C++ and JavaScript sides of the Solo observer must ship together. The launcher rebuilds when headers change. Actor and site records now carry route and lane data. The server reports accepted firearm rounds and explicit CPU retreat decisions. Older saved reports remain text.
