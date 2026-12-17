# Native mode 22 playtest changes

- Worker Codex, direct owner assignment with a temporary ticket override for the four native changes.
- Base `efd65a30`. The existing local planning note in notes/questions was left untouched.
- Scope covers the native mode 22 client, dedicated server, default controls and player documentation. No gameplay contract or ticket edits.

## Implementation status

The native renderer uses a shared gray skin and four runtime tints. The HUD and radar use team colors. The ac_desert layout provides four shuffled team areas with four starting positions each and three possible exits. The server reveals its selection after five minutes and allows extraction after ten. Other maps retain the manual exit and stock spawns.

Server timers control downing, teammate revival, bleed-out, Gather respawn and elimination. Chosen defaults include six units of range, five seconds to revive, 40 restored health, 22% crawl speed with the crouched pose and no further damage while down. The phase at downing sets the timer. The phase at bleed-out determines elimination. The deadline takes precedence over bleed-out, which precedes a tied revive.

## Build evidence

- PASS for compilation and linking on Linux x86_64 with GCC/G++ 13, using the VM's temporary native dependencies and build driver. The final build compiled 69 units and linked ac_client and ac_server. VM log in /tmp/ob-final-build.log.
- NOT RUN for gameplay, multiplayer, visual and regression checks at owner request. No simulated rounds or browser builds were performed for this change.

## Integration and limitations

Rebuild both targets for protocol -1303. The new messages carry server life state and client revive intent. The existing spawn index carries the assigned area and position. See docs/rounds-test.md for controls and launch instructions. No new dependencies or art assets.

Spawn collision adjustment and movement use existing client physics. The client checks visibility for revival. The server checks distance from reported positions. Saved scores identify reconnects by name and network address, so changing identity can evade the restriction. Placement, appearance and timing still need a live playtest.

## Changed files

- config/resetbinds.cfg, docs/rounds-test.md, docs/teams-test.md and this handoff
- source/src/clientgame.cpp, clients2c.cpp, physics.cpp, protos.h, rendergl.cpp, renderhud.cpp and rendermodel.cpp
- source/src/outbreaklayout.h, outbreakround.h, outbreakteams.h, protocol.cpp, protocol.h, server.cpp, server.h and serverevents.h
