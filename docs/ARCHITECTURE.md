# Outbreak architecture

The playable Blackwood build runs the game client and embedded simulation in **one browser tab**. Python serves files and manages optional room rosters. Closing the tab ends that simulation. Opening the same URL in another tab creates an independent game.

## Where to make a change

| Responsibility | Start here | Boundary |
| --- | --- | --- |
| Build and map generation | [build.py](../web/solo/build.py), [checkpoint.py](../web/solo/checkpoint.py) | Compile the Solo profile and generate matching map, routes and C++ layout. |
| Menu and engine startup | [index.html](../web/solo/index.html), [controls.cfg](../web/solo/controls.cfg) | Set Emscripten Module flags, load the game and translate browser input. |
| Round simulation | [server.cpp](../source/src/server.cpp), [solohandling.h](../source/src/solohandling.h), [solopacts.h](../source/src/solopacts.h) | Embedded server tracks life states, inventory and two-way partnerships. |
| CPU behavior | [solotactics.h](../source/src/solotactics.h), [solodecisions.h](../source/src/solodecisions.h) | Aggressive, cautious, opportunist and objective profiles influence movement and combat. See the [decision scenarios](../tests/outbreak/blackwood-decisions/README.md) for coordination checks. |
| Encounter pacing | [director.js](../web/solo/director.js), [outbreakdirector.h](../source/src/outbreakdirector.h) | Evaluate observations and propose responses. The engine applies world constraints to orders. |
| Feedback | [field.js](../web/solo/field.js), [telemetry.js](../web/solo/telemetry.js), [combat.js](../web/solo/combat.js) | Draw the map and combat feedback and summarize the round. |
| Local rooms | [lobby.js](../web/solo/lobby.js), [serve.py](../web/solo/serve.py), [lobby.py](../web/solo/lobby.py) | Poll a process-local roster over HTTP. No simulation state passes through this API. |

## Which build is running?

- **Local launcher** includes the map picker, diagnostics, walkthroughs and roster prototype.
- **Static player export** uses the same compiled game. [export_site.py](../web/solo/export_site.py) strips local HTML sections and copies the shared file list without the lobby client. The menu offers Blackwood CPU games. Hiding controls does not remove all underlying assets.
- **Network development profile** uses a WebSocket gateway and a separate native ENet server. Follow the [network development guide](../web/DEVELOPMENT.md) for that path. It does not connect the local lobby to a shared Blackwood round.

The [MVP contracts](../MVP/README.md) describe milestones and approval status. Use the running profile and its source to verify what players can do today.

## Refactor and packaging

The [codebase inventory](REFACTOR_INVENTORY.md) maps browser and native inputs, records a reduced-tree rebuild and proposes a Docker migration that preserves local play.
