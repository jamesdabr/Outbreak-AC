# Four teams, four players per team

The current team milestone is **four teams with a maximum of four players each**
(16 active players). This follows the owner's December 15 direction; the older
8-player survival MVP documents are historical scope for this milestone.

Use **Outbreak Teams**, mode **22** (`OBT`). The four teams are:

| Selection | Team | Label/scoreboard color |
| --- | --- | --- |
| `/outbreakteam 1` | CLA | Red |
| `/outbreakteam 2` | RVSF | Blue |
| `/outbreakteam 3` | GREEN | Green |
| `/outbreakteam 4` | GOLD | Gold |

The client displays all four roster counts and your current team. The scoreboard,
chat/reticle name labels, teammate identification and team chat use the four actual
team identities. The native client tints one shared gray skin for each team,
including the local third-person body. Personal skins are ignored in mode 22.
The radar shows teammates in the same team color. On ac_desert each team gets
a separate starting area with four positions, shuffled between rounds.

## Local playtest

Pull the updated source and **rebuild both the native client and dedicated server**
using your platform's native build tools. The fork protocol is now **-1303**;
previous binaries and stock AssaultCube clients cannot join this version.

For a quick one-client check, start the newly built native client, open its console
and run these commands separately after each map finishes loading:

```text
/mode 22
/map ac_desert
/outbreakteam 3
/team
/outbreakteam 4
/team
```

`/team` must report GREEN, then GOLD. Changing active teams uses the engine's
normal death/respawn behavior; press Fire to respawn on your selected team.
Open the scoreboard: all four teams and their
rosters appear. The in-game menu also offers **Choose team (4 players maximum)**.
The mode menu contains **Outbreak Teams (4 x 4)**. `/team SPECTATOR` releases your
slot. `/outbreakteam 1` joins CLA if it has room. Team changes are locked while downed or eliminated.

For multiple local clients, run a newly built private dedicated server from the
repository root, for example on Linux:

```sh
./source/src/ac_server -i127.0.0.1 -f28763 -c20 -Aconfig/outbreak-teams-server.cfg
```

Connect each newly built client using `/connect 127.0.0.1 28763`. Select mode22 and
ac_desert on that server, then use the team commands above. With the default LAN
profile no master/secret key is supplied and account authentication is disabled. The example allows20 connections
so an extra observer can test a full16-player roster; only16 can be active.
For LAN testing on another machine, use your intended private bind address.

## Server rules and checks

- New arrivals automatically join the smallest team with an available slot.
- A fifth member of any team is rejected by the server, even for an admin-forced
  switch. A failed switch preserves the player's current team.
- Loading, alive and dead members all reserve their team slot. Dying or respawning
  cannot evade the cap or silently change teams.
- Spectating, switching teams successfully or disconnecting releases the old slot.
- If all four teams are full, an additional connected player remains a spectator.
- Automatic balancing and shuffle do not move these rosters during play.
- Match-team-size settings cannot increase the limit beyond four.

Test with five players requesting the same team: four may join; the fifth receives
an explicit full-team message. Then free a slot by spectating/disconnecting and
retry. Fill all four teams and verify another player cannot become active. Check
that two connected clients show the same roster changes and team messages.

## Automated checks

With the standard native server build dependencies installed, on Linux:

```sh
make -C source/src CXX=g++ test-outbreak-teams
```

This runs allocation/identity checks and the production server admission/packet
handler with simulated local clients. It checks16 members, full-team/admin denial,
loading/dead reservation, respawn identity, release/rejoin, invalid requests and
legacy-mode guards. It starts no sockets or workers. These simulated participants
are not a16-person network playtest.

Mode 22 has server-controlled rounds, teammate revives and one randomly selected exit on ac_desert.
See [rounds-test.md](rounds-test.md). Extraction outcomes are individual; kills do
not award extraction wins. Legacy flag modes
retain their two-side rules; the extra sides are admitted only in mode22. The
browser build and gateway have not been rebuilt or playtested for this change.
