# Blackwood Solo hit feedback and scoring

- Worker — Codex, coordinating chat
- Ticket and phase — Direct owner request under the standing browser Solo override. No contract or ticket changes.
- Base — 4187351a. The existing .gitignore edits and four untracked question notes remain separate.
- Changed files — source/src/{entity.h,outbreaksolo.h,soloinfected.h,solorender.h,vertmodel.h}, web/solo/{README.md,field.js,index.html,telemetry.js,telemetry-scenarios.cjs} and this handoff.
- Patch — commit containing this note.

## Acceptance evidence

Linux x86_64 DO-Regular VM, Emscripten 7.0.0 and headless Chromium 158 using software rendering.

- PASS — Build from the root with `python3 -B web/solo/build.py /tmp/obweb/build-out` in the Emscripten environment and repeat with `--current`.
- PASS — Run `node web/solo/telemetry-scenarios.cjs`. The 45 Walker, one Stalker and one Brute example earns 2,340. Additional cases exercise repeat entries, capped defense, assists, revive cooldowns, time spent down, enemy versus friendly kills, shared MVP ties and squad eligibility. Director, graphics, music and radio scenarios also passed.
- PASS — Temporary browser fixture with three stationary 54 HP Walkers. Fire a pistol at chest height, then a sniper at a second torso and a third head. The pistol left 36 HP and a moving stain. The body kill followed the regular collapse. The headshot suppressed the corpse and produced blood and bouncing fragments. The two kills awarded ten points and one fatal headshot. A synthetic Results snapshot displayed the category totals, MVP and qualifying squad. Fixture changes were confined to a separate build.

## Implementation status

The emitted hit and kill events, mesh tinting, flinch, existing blood particles and gib effects run in browser Solo. A firearm ray must first hit the existing collision cylinder, then cross a smaller sphere near the top for headshot credit. This approximates the head independently of the animated skin. Damage and strike timing are unchanged. Close or scoped wounds are per actor and only drawn at full detail. Distant CPU hit effects are skipped beyond 60 units. A fresh spawn clears previous animation and wound state.

The first scoring rules are recorded in web/solo/README.md. Points are derived from Solo telemetry. Tab shows personal totals and the results dialog shows the breakdown. An eliminated player retains earned points and contributes to squad totals. At least one squad member must extract to qualify. Only extracted players qualify for MVP.

## Integration and questions

Existing local Solo callbacks now include a headshot event. No new asset pack or dependency. To reproduce manually, start `./play-browser.sh`, choose Blackwood Solo, compare pistol body hits with lethal rifle shots, and inspect Tab, the results dialog and Settings → Director logs → Round review. A complete Mac round, final scoring balance and frame cost in a wounded extraction crowd remain unverified. The previously reported intermittent translucent geometry remains unconfirmed.
