# Browser configuration

Run commands from the repository root on macOS or Linux. The local game needs Bash, Git, Python 3.10 or newer and a desktop WebGL browser with mouse capture. Start with Chrome or Chromium. No application secrets or database URL are required.

| Setting | Default and effect |
| --- | --- |
| `XDG_CACHE_HOME` | Falls back to `$HOME/.cache`. The launcher uses `outbreak-browser/solo-7` beneath it and keeps the managed SDK in `outbreak-browser/emsdk`. |
| `PATH` | [compile.sh](../web/solo/compile.sh) checks for Git and Python. If rebuilding, it looks for Emscripten 7.0.0 via `em++` and prepares the pinned SDK if needed. Allow network access for missing tools and ports. |
| `./play-browser.sh --no-open` | Start without opening the default browser. Use the exact printed URL. The launcher tries `127.0.0.1:54614` and asks the OS for another port if busy. |
| `TMPDIR` | [build-client.sh](../deploy/build-client.sh) creates scratch space here, defaulting to `/tmp`. Its optional argument selects a new output directory, default `deploy/out/site`. |
| `CHROMIUM_PATH` | Optional browser executable for [menu-smoke.cjs](../tests/solo/menu-smoke.cjs). This check needs Node.js, Playwright, Chromium and both local servers. |

## Where settings live

- [Client build flags](../web/build/client-config.json) feed the [Solo builder](../web/solo/build.py), which adds JPEG support to the image port. The builder checks output and input timestamps before reusing the cached bundle.
- [controls.cfg](../apps/player/controls.cfg) supplies game bindings. The browser menu handles additional keys, pointer capture and settings. See [browser storage](DATABASE.md) for saved preferences.
- [Lobby constants](../tools/local/lobby.py) set capacities, the 30-second countdown and 15-second membership lease. The lobby and Director read the [same seat limits](../assets/manifests/rosters.json).
- For a static preview, serve the [export directory](WORKFLOWS.md) over HTTP with `.wasm` served as `application/wasm`. The local launcher and Python lobby are unnecessary for the exported game.

## Quick checks without compiling the game

```sh
python3 -B -m unittest tests/solo/lobby_test.py
python3 -B -m unittest tests/solo/site_files_test.py
node tests/solo/rogues-scenarios.cjs
```

These exercise room transitions, packaging with fixture files and Rogues logic. For browser coverage follow the [two-server smoke test](player-menu-and-online.md).
