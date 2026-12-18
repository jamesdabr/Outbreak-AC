# Blackwood Solo Director review

- Worker /root/director on MAIN-director, owner-directed browser Solo playtest, base 49a1f2ff. The standing ticket exception applies. No governance or multiplayer changes.
- Changed web/solo/director.js and web/solo/director-scenarios.cjs. Preserved the pre-existing .gitignore edits and four question notes. Other workstreams own their concurrent edits. No staging or publication by this worker.

## Acceptance evidence

- PASS on Linux, Node v26.13.0. Run `node --check web/solo/director.js` then `node web/solo/director-scenarios.cjs`. Verified 21 named scenarios and 152,096 population combinations, including pending allocations, overlapping regions, unavailable sites and unique actor/site reservations.
- PASS with `node web/solo/director-scenarios.cjs --json`. Parsed all 21 generated reports. The synthetic four-player 111-shot case set a 49-Walker target, redirected four idle Walkers and requested 15 new Walkers plus one Screamer on the first scan.
- PASS through the observer API with simulated engine callbacks. Exercised both boundaries of each noise band, higher noise breaking recovery, partial and rejected waves, a 43-Walker overrun assembled over three scans, Predator replacement, nearest idle redirection at cap, 80-unit exit grouping, changing defense timestamps, paused defense pressure, rejected Apex retry, accepted Apex exclusion and reset.
- NOT RUN by this worker in an actual match. The coordinating agent owns integrated browser validation. These tests do not establish browser performance at peak occupancy or the number of enemies that reach the player.

## Implementation status

The Solo Director requests at most 96 living Walkers and three Predators, including one Apex per round. During a rolling 15-second window, 0–5 shots target 6–10 nearby Walkers, 6–15 target 10–14, 16–30 target 14–18, 31–60 target 20–25, 61–100 target 30–40 plus a Predator, and 101+ target 40–60 plus a Predator. The seeded surprise can also turn one post-Gather firefight into an overrun. Scheduled hordes target 15–25. Exit pressure targets 25–40 even during a defense pause.

Each scan can redirect 16 idle Walkers and request up to 16 new actors. A partially accepted wave retries after three seconds and retains its unfilled order for up to 18 seconds. Stronger noise can bypass regional recovery. In the last 30 seconds before the exit phase, unrelated spawns start leaving room for 25 Walkers and one Predator. On-screen actors are never forcibly evicted by this policy.

## Integration and questions

The observer still accepts the original bridge calls. `defend(boarding, remainingMs, paused)` updates the offer on each call, and exact exit coordinates are hidden until phase 2. The optional second argument to `observe` supplies a fixed test seed generator. Browser play still uses crypto.getRandomValues. Decisions expose a local goal and wave details. Existing C++ validation remains authoritative for each requested spawn and redirection. No new dependency.
