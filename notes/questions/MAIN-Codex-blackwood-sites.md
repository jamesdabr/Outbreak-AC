# Blackwood helipad and railway yard

- Author / worker — Codex, owner chat
- Ticket and revision — No matching release at 362aa4b3
- Phase and contract revision — Browser solo map expansion, unassigned
- Exact clause or interface affected — AGENTS.md release requirement and site-specific browser configuration
- Status — OPEN (lead resolution is recorded separately)

## Question

Does the checkpoint exception extend to the two remaining extraction sites and their browser integration?

## Evidence and impact

The existing web/solo/checkpoint.py generator creates only the highway gate. The solo server selects that fixed exit. The existing map-specific approval identifies only the military checkpoint.

## Options for owner and lead

Extend the exception to both sites on one connected map. Keep normal solo selection random, and allow deliberate inspection of each site in walkthrough. Alternatively retain the proposal until released.

## Work paused

Generation, browser, navigation and local launch await the owner reply. Layout review and stock asset inventory can proceed.
