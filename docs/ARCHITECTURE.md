# Outbreak architecture

Blackwood **VS CPU** runs the game client and embedded simulation in **one browser tab**. Python serves files and manages optional room rosters. Closing the tab ends that simulation. Opening the same URL in another tab creates an independent game.

**Online Blackwood** uses the same browser renderer. The [production image](../deploy/combined/Dockerfile) runs Caddy and the match process inside one web service. A [dedicated match service](../services/match/server.cjs) loads an isolated [server build](../services/match/build.py) of the same Blackwood map, game rules and Director per room. The [input and snapshot code](../source/src/matchauthority.h) assigns two human slots and leaves the remaining slots to CPUs. Each browser receives its own filtered view. [Online setup and limits](player-menu-and-online.md) cover pairing and hosting.

## Where to make a change

| Responsibility | Start here | Boundary |
| --- | --- | --- |
| Build and map generation | [build.py](../web/solo/build.py), [checkpoint.py](../tools/content/checkpoint.py) | Compile the Solo profile and generate matching map, routes and C++ layout. |
| Zombies and sprites | [Content guide](CONTENT.md), [manifests](../assets/manifests/), [generators](../tools/content/) | Register Walker variants and browser sprites, then inspect them locally. |
| Menu and engine startup | [index.html](../apps/player/index.html), [controls.cfg](../apps/player/controls.cfg) | Set Emscripten Module flags, load the game and translate browser input. |
| Round simulation | [server.cpp](../source/src/server.cpp), [solohandling.h](../source/src/solohandling.h), [solopacts.h](../source/src/solopacts.h) | Embedded server tracks life states, inventory and two-way partnerships. |
| CPU behavior | [solotactics.h](../source/src/solotactics.h), [solodecisions.h](../source/src/solodecisions.h) | Aggressive, cautious, opportunist and objective profiles influence movement and combat. See the [decision scenarios](../tests/outbreak/blackwood-decisions/README.md) for coordination checks. |
| Encounter pacing | [director.js](../apps/player/director.js), [outbreakdirector.h](../source/src/outbreakdirector.h) | Evaluate observations and propose responses. The engine applies world constraints to orders. |
| Feedback | [field.js](../apps/player/field.js), [telemetry.js](../apps/player/telemetry.js), [combat.js](../apps/player/combat.js) | Draw the map and combat feedback and summarize the round. |
| Online Blackwood | [coop.js](../apps/player/coop.js), [onlineview.h](../source/src/onlineview.h), [game.cjs](../services/match/game.cjs) | Send controls, render snapshots and simulate a full Blackwood round. |
| Local rooms | [lobby.js](../tools/local/lobby.js), [serve.py](../tools/local/serve.py), [lobby.py](../tools/local/lobby.py) | Poll a process-local roster over HTTP. No simulation state passes through this API. |

## Which build is running?

- **Local launcher** includes the map picker, diagnostics, walkthroughs and roster prototype.
- **Static player export** uses the same compiled game. [export_site.py](../web/solo/export_site.py) strips local HTML sections and copies the shared file list without the lobby client. The menu offers Blackwood CPU games. The Blackwood asset profile omits Desert, developer walkthrough resources and unrelated stock map models. Recon and siren props remain available during the run.
- **Connected player** adds **Play online** when the match service answers through Caddy.
- **Network development profile** uses a WebSocket gateway and a separate native ENet server. Follow the [network development guide](../web/DEVELOPMENT.md) for that path. It does not connect the local lobby to a shared Blackwood round.

The [MVP contracts](../MVP/README.md) describe milestones and approval status. Use the running profile and its source to verify what players can do today.

## Refactor and packaging

The [codebase inventory](REFACTOR_INVENTORY.md) maps browser and native inputs, documents a reduced-tree rebuild and links to the [Docker builds](../deploy/README.md) and local play checks.
