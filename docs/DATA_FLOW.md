# Data flow

## From repository to browser

1. [build.py](../web/solo/build.py) reads the client object list from the engine Makefile and flags from [client-config.json](../web/build/client-config.json). It stages selected game assets and controls. [checkpoint.py](../tools/content/checkpoint.py) generates Blackwood map data, navigation routes, a layout header and the overview.
2. Emscripten compiles the Solo profile with `OUTBREAK_BROWSER_SOLO`. The browser loads `game.js`, runs `game.wasm` and mounts preloaded `game.data` under `/outbreak`.
3. [site_files.py](../web/solo/site_files.py) maps URLs to generated files and repository resources. Both serving and exporting prepend the web revision to `field.js`. The engine stamp can differ when JavaScript changes without a recompile. [solo_version.py](../web/solo/solo_version.py) marks relevant uncommitted changes with `+local` and uses `unknown` if Git lookup fails.

## From input to round review

[Menu launch](../apps/player/index.html) sets map, mode and walkthrough flags on the Emscripten Module. A normal Blackwood round creates a Director observer. A walkthrough skips it.

For example, pressing **T** while a pact offer is visible copies the offered survivor ID into the request field. The [pact logic](../source/src/solopacts.h) tracks partner IDs in both directions. The resulting group affects ally markers and extraction capacity. Boarding still consumes one seat per person.

The [embedded server](../source/src/outbreakdirector.h) supplies observations to the [Director](../apps/player/director.js). It evaluates regional pressure, phase and population, then returns orders for the engine to apply. A proposed spawn can fail world checks. Compare accepted activity with decisions when investigating a quiet encounter.

[Field](../apps/player/field.js) combines updates with [telemetry](../apps/player/telemetry.js) for the HUD and review. It saves after five seconds of simulation time since the last save, when the document becomes hidden during play and at round end. See [record layouts and retention](DATABASE.md).

## From invite to roster

The launcher reads the room code from the invite fragment `#join/<code>`. Joining sends the code in a [POST body](API.md). The tab retains its returned token in memory and uses it to poll. The Python process returns a fresh roster to each caller. Positions, combat events and Director history stay outside this exchange.
