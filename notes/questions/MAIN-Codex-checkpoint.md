# Military checkpoint browser playtest

- Author / worker — Codex in the owner chat
- Ticket and revision — No matching release at 3a1d381a. T006 revision 0.2 is draft and unassigned.
- Phase and contract revision — First extraction environment, unassigned
- Exact clause or interface affected — AGENTS.md release requirement and browser solo map selection
- Status — OPEN (lead resolution is recorded separately)

## Question

Does the owner's exception for browser solo extend to building and loading the first checkpoint environment and generating its navigation data?

## Evidence and impact

The existing web/solo/build.py, source/src/outbreaksolo.h, source/src/browser_map_profile.h and source/src/outbreaklayout.h bind solo to Desert. The Blackwood candidate generator is a separately scoped 128-square data artifact.

## Options for owner and lead

Extend the exception to an isolated, selectable checkpoint playtest with stock local assets, an original layout and a single active destination, keeping Desert available. Alternatively, retain the design only until a map ticket is released.

## Work paused

New generator and browser integration await confirmation. Read-only asset inventory and the layout proposal can proceed independently.
