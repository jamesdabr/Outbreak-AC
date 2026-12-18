# Blackwood Solo CPU squads

- Worker `combat`, owner-directed MAIN-cpu follow-up to `49a1f2ff`. No gameplay contract or ticket revisions changed.
- Updated `source/src/outbreaksolo.h`, added `source/src/solotactics.h` and this handoff. Preserved the lead's grenade targeting and teammate rescue changes in the shared header. Other workstreams and pre-existing local edits were left alone.

## Implementation status

Assign each team a unique shuffled strategy each round and log its intended run departure. Relative to the start of Make the run, the objective squad moves at 0–19 seconds, aggressive at 35–54, opportunistic at 80–99 and cautious at 130–149. Combat, rescues, equipment shortages and following the human can delay movement. These are provisional playtest values.

CPUs use only public candidates in Make the run. Each approach has its own patrol distance. Aggressive squads investigate hostile fire. Cautious squads maintain a shorter engagement range, search farther for supplies and patrol away from recent gunfire. Opportunists investigate fresh shots and can finish visible enemy casualties from farther away. Standing threats and nearby teammate rescues take priority over finishing. Returning CPUs seek firearms and regroup around the human or longest-standing teammate. Exhausted duplicate firearms can be exchanged with the normal pickup action.

Defenders spread around the confirmed exit. They target the boarding area only after the server opens it. Blocked movement triggers a short sidestep in Blackwood. Desert retains its original jump response and single exit. The preview update still returns before squad planning.

## Acceptance evidence

- PASS on Linux using the integrated Emscripten 7.0.0 syntax check documented in `MAIN-combat.md` with the generated checkpoint header.
- PASS using a temporary GCC 13.3 AddressSanitizer and UndefinedBehaviorSanitizer harness. The harness compiled the actual tactics and decision routine with simulated movement, sight, loot and firing. It checked 100 round resets with four strategy events each, ordered departures, all eight public masks, unchanged destinations when only the hidden coordinates differed, returning CPU leadership, rescue and threat precedence over executions, perimeter defense, boarding, and the distinct Blackwood and Desert stuck responses.
- PASS with the generated `checkpoint.Site().build()` and `routes()` graph. For every exit, project the 16 defense offsets from `rallypoint` to the nearest route nodes. Each exit had 16 distinct targets. The nearest target was 8.49 units from the center and the farthest 25.46, inside the 32-unit defense zone and outside the four-unit boarding circle.
- PASS with `git diff --check -- source/src/outbreaksolo.h`.

## Integration and questions

The existing event bridge receives `strategy` with team index, target -1, strategy index and departure time in elapsed match milliseconds. No new dependencies or network messages. The lead handles the integrated browser playtest. Actual crowd movement through blocked paths, tactical balance and full-round performance remain unverified by this worker.
