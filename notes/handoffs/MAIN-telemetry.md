# Blackwood match review and survivor histories

- Worker /root/lives, MAIN-telemetry. Wave 2 follow-up under the coordinating lead's owner-directed Solo playtest assignment. Base 49a1f2ff plus Wave 1 integration.
- Changed web/solo/field.js and added web/solo/telemetry.js and web/solo/telemetry-scenarios.cjs. Preserved the lead's candidate markers, boarding UI and other in-progress edits. No contract, dependency or ticket changes.

## Implementation status

Settings → Director logs now offers the complete report, review, raw decisions or an individual survivor's history. Copy log follows the selection. Existing saved rounds remain readable. Page hide and hidden-tab saves supplement the five-second snapshots.

The review tracks actual HP loss and its source, weapon and species attribution, attacks and victim hits separately, stalls, deaths, revives, redeployments, squad plans and wipes, defense presence, extraction, population and visible-frame intervals. Each horde member is associated with its latest accepted order using the engine slot until a new assignment, retirement or death. The report counts contacts per assignment. It does not claim that proximity alone caused damage. PvP encounters reset after 15 seconds without damage between that pair. Infected encounters use the same gap across all infected for each player. Loadouts are sampled every 30 seconds.

Storage is bounded to the last 80 history entries per survivor, 100 detailed waves and 260000 characters of decision snapshots per match. Omission labels identify clipped sections. Totals cover the entire observed match. Browser quota may limit how many of the last five local rounds can be retained.

## Acceptance evidence

- PASS with node web/solo/telemetry-scenarios.cjs and Node syntax checks. Scenarios exercise reused pool slots, continuation orders, retirement, kills, Apex hits, sources of damage, encounters, redeployment, defense intervals, a hidden-tab gap and history clipping.
- PASS on Linux in Chromium with a temporary Playwright fixture loading the launcher via request interception. Injected controlled report snapshots including 3000 extra decision updates, an interrupted save, an extracted round, an old log and a malformed entry. Confirmed section choices, omitted snapshot notice, summary, loadout history and the exact clipboard text. The fixture at /tmp/obweb/lives_telemetry.mjs does not ship.
- NOT RUN by this worker. A full macOS browser match, performance benchmarking and the integrated Wave 2 game. The lead owns the launcher wiring and integrated build.

## Integration and questions

Run ./play-browser.sh and complete or interrupt a Blackwood match. Return to the menu and open Settings → Director logs. Choose the round, select a section and copy the log. Frame statistics measure wall-clock intervals between visible HUD updates, excluding hidden tabs. They are not GPU timings.
