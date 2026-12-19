# Blackwood Solo squad HUD

- Worker — Codex, coordinating chat
- Ticket and revisions — Owner-approved Solo HUD iteration under the standing override. No MVP contract or ticket changes.
- Base — f3c2d295. Existing .gitignore edits and four untracked question notes excluded.
- Changed files — source/src/server.cpp, web/solo/index.html, web/solo/field.js, web/solo/README.md and this handoff.
- Reference — commit containing this note.

## Acceptance evidence

Linux x86_64 VM, Emscripten and headless Chromium with software rendering.

- PASS — Build with `python3 -B web/solo/build.py /tmp/obweb/build-out` in the Emscripten environment. Verify with `--current` and `node --check web/solo/field.js`.
- PASS — Launch Blackwood with `./play-browser.sh`, take control, move and hold M. At 1280 × 720 the active roster measured 74 × 59 px, previously 325 × 74 px. Live screenshots showed numbered squad rows, overhead and edge indicators, matching minimap and map identifiers and hidden world pins while the map was open.
- PASS — A temporary browser harness supplied overlapping positions, a downed teammate at 3 by 4 units, an 18-second return, a blocked sightline, behind-camera positions and an eliminated player. At 960 × 540, 1280 × 720 and 1920 × 1080 it checked badge spacing, 5-unit rescue distance, countdown, marker clearing, muted occlusion, turn direction and recovery.

## Implementation status

The browser Solo roster receives teammate state, redeployment seconds and camera projection in place of health. World and minimap identifiers use squad order. The health and life mechanics, scoring and enemy visibility are unchanged. Down and return checks used simulated callback inputs. A full round with a natural redeployment was not run.

## Integration and questions

The embedded browser onSquad callback and Field.mate changed together. Rebuild the browser bundle with the matching page. Occlusion uses the engine's geometry sightline to the teammate's torso. A decorative prop without collision geometry may leave a marker bright. No new assets or dependencies.
