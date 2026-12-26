# Outbreak codebase inventory and Docker refactor

26 December 2026 · Baseline `697fb5fd56008ed919aa6be926526e9cccf6d8c4` on `origin/main` · Linux x86-64

**Start by separating the build inputs for the player site and native host.** Keep the engine in one place and preserve `./play-browser.sh`. A fresh directory containing only 1,775 selected files rebuilt the same WebAssembly and game data as the full 4,569-path repository. That gives us a tested starting point for the client Docker build without removing any source.

The immediate deliverable is a Blackwood CPU game. A private Desert server and a local roster prototype exist separately. A shared Blackwood match still requires engineering. No production deployment or source removal is part of this inventory.

## What the repository contains

[All 59 groups and their measured roles](inventory/groups.csv) · [Browser and launcher inputs](inventory/browser-inputs.txt) · [Native draft inputs from Git](inventory/native-inputs.txt)

| Boundary | Paths | Meaning |
| --- | ---: | --- |
| Tracked baseline | 4,569 | 115.54 MiB of Git blobs including 19 symlink records. Excludes history, caches and local drafts. |
| Browser and launcher | 1,775 | 52.35 MiB. Includes production, developer tools and both entry points. |
| Native build context from Git | 121 | Selected by the local server draft. Two additional local files supply the startup script and map rotation. |
| Common to both | 93 | Count once when staging the union. Includes engine code, ENet and Desert. |
| Outside both selections | 2,766 | 62.04 MiB. Includes tests, documentation, other game profiles and platform support. **Review consumers before deletion.** |

The browser count breaks down into 140 compiler inputs, 1,562 source files copied into the pack, 49 website sources, 18 recipes or supporting inputs, four launcher-only files and two export-only files. A copied asset can be overwritten, transformed or unused at runtime. Compiler dependencies include headers and data read during compilation.

### Keep, separate or retire

| Area | Recommended disposition | What would break if removed now |
| --- | --- | --- |
| [Launcher](../play-browser.sh), [exporter](../deploy/build-client.sh), [web/solo](../web/solo/) | Keep both entry points. Separate browser UI, generators, local tools and tests behind them. | Local play, debug tools, lobby, static export and content generation share this directory. |
| [source/src](../source/src/), [source/enet](../source/enet/) | Keep shared. Extract browser bindings from round rules incrementally. Keep the Makefile until both builders have explicit source lists. | The browser parses `CLIENT_OBJS`, compiles 53 C++ and eight C files and includes an embedded server. The native target compiles eight C++ files and builds bundled ENet. Both compiler scans read 47 common files. |
| [web/build/client-config.json](../web/build/client-config.json), [original pack](../web/assets/original/pack-root/), [controls](../web/solo/controls.cfg) | Keep in the client build stage. Preserve overlay order and virtual paths. | The builder reads the flags, copies the base pack, overlays stock content, generates assets and injects bindings. Moving only `web/solo` loses required inputs. |
| [packages](../packages/), [bot](../bot/), [config](../config/) | Split by profile using explicit inputs. Keep originals, credits and licenses until every consumer is mapped. | Today the build copies 927 model files, 516 textures, 50 misc files and 16 crosshairs. It also requires Desert's map and waypoint graph, default map settings, the Desert preview and nine weapon sounds. |
| [web/transport](../web/transport/), [web/server](../web/server/), [web/visible](../web/visible/), other [web/assets](../web/assets/) and [web/build](../web/build/) profiles | Isolate as networking and prototype work. Retain the gateway, ENet bridge, vendored dependency notices, server recipes, tests and asset provenance. | These support separate network, stock, greybox and Swamp experiments. The [network guide](../web/DEVELOPMENT.md) and [visible profile](../web/visible/README.md) describe their different assumptions. |
| [source/outbreak](../source/outbreak/), [source/tests](../source/tests/), [tests](../tests/), browser checks, `web/{qa,repro,world}` | Keep as portable components, verification and evidence. Run outside final images. | Numeric, map, protocol, gameplay and reproducibility checks have consumers beyond Solo. The [reviewed source list](../web/repro/source-files.txt) names 900 paths, including 742 outside the two selections. |
| `MVP/`, `notes/`, `tickets/`, `docs/`, root governance and audits | Keep searchable in Git. Exclude from runtime except required distribution notices. | Project decisions, compatibility history and test provenance would be lost. The first three directories alone contain 1,456 files. |
| `bin_*`, root desktop launchers and installers, `source/{xcode,vcpp,codeblocks,lib,include,dev_tools,tools,doxygen}`, `mods/`, `demos/`, `screenshots/` | Exclude from both images. Review retirement per platform. Keep the root browser launcher. | Native desktop builds, installers and older manifests can reference these. [Linux CI](../.github/workflows/build-linux64.yml) still builds and installs desktop binaries. Audit that workflow and `.travis.yml` before retiring their inputs. |

### What to remove first

1. **From runtime images immediately** — omit compilers, source trees, test fixtures, raw playtest captures, local preferences, credentials, Git metadata and caches. Publish only the generated site or the selected host runtime. Keep the developer lobby loopback-only.
2. **From the player build after a profile split** — remove the Desert CSS dependency and preview, walkthrough diagram, Desert routes and map only from the Blackwood player profile. Keep Desert for local play and native checks. The export currently strips HTML while still shipping `desert.jpg`, `checkpoint.svg` and a shared data pack. Test for missing requests and hidden fallback loads.
3. **From Git only after retiring consumers** — start with the desktop-only binaries and project files. `bin_win32` and `source/{xcode,vcpp,codeblocks,lib,include}` total 266 paths and 14.61 MiB, with 162 paths named in the reviewed source list. Separately, 151 audio files, 89 map files and 43 waypoint files outside both selections total 22.54 MiB. Check desktop, Swamp and asset recipes before archiving any of them. Neither set reduces the current player download.

For each retirement, list consumers and notices, preserve a recoverable commit, migrate or retire dependent checks, then remove one family in an isolated commit. Rebuild surviving profiles from a fresh checkout. Revert that commit on unexpected asset, gameplay or packaging changes. Do not rewrite history.

## Where the player bytes go

The fresh export contains **53 files, 103.13 MiB uncompressed**. Four are generated outputs (`game.js`, `game.wasm`, `game.data`, `blackwood.svg`). [site_files.py](../web/solo/site_files.py) supplies 49 more sources, including 38 audio files. [export_site.py](../web/solo/export_site.py) removes local HTML regions. The local server adds `/lobby.js` and `POST /lobby`.

| Measured output | MiB | Refactor implication |
| --- | ---: | --- |
| Entire `game.data` | 94.90 | 92.02% of the site. Its 1,690 virtual files were checked against a second staging run. |
| ↳ `packages/models/outbreak/` | 64.20 | Includes 38 generated MD3 files at 44.85 MiB and PNG skins at 17.92 MiB. Measure generated geometry and textures first. |
| ↳ `packages/textures/` | 12.46 | Replace directory copies with dependency lists derived from map settings and runtime observations. |
| ↳ `packages/models/mapmodels/` | 11.67 | Collect model references across map generation, all exits and encounter types before pruning. |
| Score files outside the pack | 4.18 | Keep playback assets separate from source tools and previews. |
| `game.wasm` | 2.24 | Retain the engine baseline while measuring content changes. |

Indented rows are subsets of `game.data`. Sizes exclude HTTP compression. The pack contains identical Farmhand and Crawler skin bytes twice (1,565,677 bytes per copy). Test a shared skin path first. Keep both rigs, check every detail level and compare transfer size, load time, memory and visuals. Avoid inferring asset use from the menu or one playthrough.

## Proposed boundaries

Keep the current paths working until each replacement passes its checks. The names below describe the target structure.

```text
play-browser.sh                 stable local command, no Docker required
apps/player/                    menu, browser bindings, HUD, settings, audio
tools/content/                  map, route, layout and model generators
tools/local/                    debug launcher, walkthroughs, roster prototype
source/src/ + source/enet/      shared engine and native entry point
assets/manifests/               profile inputs, virtual paths and notices
services/match/                 future lobby, WebSocket gateway, process supervisor
deploy/client/                  client Dockerfile, static serving configuration
deploy/server/                  host Dockerfile, private seed and startup configuration
tests/ + docs/                  regression coverage, decisions and runbooks
```

| Target | Build and runtime contract |
| --- | --- |
| Local | Preserve `./play-browser.sh --no-open`, cached Emscripten 7.0.0, loopback port 54614 with fallback, browser history, both maps, debug menu and lobby tests. Keep `XDG_CACHE_HOME` support. |
| Player | Use a pinned Emscripten builder to run `deploy/build-client.sh` into a fresh directory. Copy only that directory and reviewed notices to a minimal HTTP image, or export the same directory for static hosting. Serve Wasm as `application/wasm`. Keep secrets and the local Python server out. |
| Match host | Compile bundled ENet and `make -C source/src CXX=g++ server` in a Linux builder. Copy the stripped server, runtime libraries, reviewed seed, notices and entry point into a non-root runtime. Keep native UDP on loopback. The planned lobby and gateway must own the public HTTP/WebSocket listener and health check before this becomes a hosted game service. |

**Current gap.** At the baseline only `deploy/.gitignore` and `deploy/build-client.sh` are tracked under `deploy/`. The workspace also contains local drafts of `.dockerignore`, `deploy/Dockerfile.server`, `deploy/start-server.sh`, `deploy/maprot.cfg`, `deploy/render.example.yaml` and `deploy/README.md`. The example describes static hosting. There is no tracked production Docker setup. The draft root ignore file excludes the player sources. It admits all top-level engine headers, including Solo headers that the standalone compiler never reads. Use separate Dockerfile-specific ignore files or explicitly staged contexts to avoid breaking the client build.

The draft server is configured to start a two-client Desert Teams process on `127.0.0.1:29863`. Its selected inputs compiled in an isolated directory, yielding a 747,136-byte stripped Linux binary. This measured the local toolchain, outside Docker. Docker socket permission was denied. Image build, runtime permissions, shutdown and Render deployment remain unverified.

**Multiplayer dependency.** [server.cpp](../source/src/server.cpp) includes [outbreaksolo.h](../source/src/outbreaksolo.h) under `OUTBREAK_BROWSER_SOLO`. It couples the round to browser calls and local slot zero. The [gateway](../web/transport/gateway.cjs) has fixed local origins, ports and two admission capabilities. The [lobby](../web/solo/lobby.py) manages rosters only. Extract shared simulation rules, map data and the Director interface before connecting these pieces. Require two independent clients to agree on movement, damage, loot, CPU state, clock and extraction after the creator leaves.

## Work order and acceptance

| Order | Change | Evidence required before proceeding |
| --- | --- | --- |
| 1 | Establish a reliable test baseline and one source of truth for roster limits. | Resolve the supply and pact checks below. Decide whether future online capacity follows Solo. Keep Online out of the player export. |
| 2 | Review and version the container drafts. Build isolated client and private host contexts in CI. | A clean clone builds both without workspace-only inputs. Inspect final file lists, notices, non-root execution, writable paths, health, shutdown and port exposure. Verify asset rights against [credits](package_copyrights.txt), [player models](../packages/models/playermodels/license.txt) and [weapons](../packages/models/weapons/license.txt) before distribution. |
| 3 | Separate packaging, generators, local tools and UI one component at a time. | Preserve commands, relative imports, source lists, cache invalidation, revision stamps, generated map/layout agreement and browser storage. Compare outputs before optimizing. |
| 4 | Split Blackwood and developer asset manifests, then optimize the pack. | Verify Squads, Rogues, Desert, walkthroughs, settings, audio, infected, all exits and a full round. Investigate every missing file. Record before/after bytes and frame timing. |
| 5 | Retire agreed platforms and redundant profiles independently. | Check CI, scripts, manifests, tests and notices for each removal. Keep a rollback commit. Continue [shared-match work](player-menu-and-online.md) separately. |

## Reproduce the inventory

The lists under `docs/inventory/` are snapshots. A trailing slash includes tracked descendants **at the pinned revision**. They are unsuitable as permanent wildcard permissions. In `groups.csv`, each tracked path belongs to one group. Role columns count paths and can overlap. Native runtime counts only tracked files copied directly into the draft final stage. The generated binary, libraries and two local seed files are additional. `repro_list` records membership in the historical source list.

From the repository root with Bash, Python 3.10+, Git and Emscripten 7.0.0 available, run the following to reconstruct the browser selection. The build can download missing tools and ports.

```bash
set -euo pipefail
rev=697fb5fd56008ed919aa6be926526e9cccf6d8c4
scratch=$(mktemp -d)
mkdir "$scratch/client"
git ls-tree -rl "$rev" | awk '{n++; bytes+=$4} END {print n, bytes}'
inputs=()
while IFS= read -r path; do inputs+=("$path"); done < docs/inventory/browser-inputs.txt
git archive "$rev" "${inputs[@]}" | tar -xf - -C "$scratch/client"
(cd "$scratch/client" && ./deploy/build-client.sh "$scratch/site")
find "$scratch/site" -type f | wc -l
```

The baseline count is 4,569 paths and 121,151,998 blob bytes. The selected browser tree came from Emscripten dependency files, traced pack copies, generator and launcher inspection and the route table. Native inputs came from the draft context patterns, ENet dependency records and the standalone compiler scan. The reduced build produced 51 byte-identical site files. Only the Git revision stamps in `field.js` and `game.js` differed outside a checkout. Both builds produced the following SHA-256 digests.

```text
906f5cf131890b48c9aef871315cafde894bf673e58f90d8ee7ab4bfd0d366e1  game.wasm
a3af9202f0bf18e4e5bc7af3339778055558c72e4fb69e5d8d259f0e44a5041d  game.data
```

### Baseline checks

- The [browser smoke test](../web/solo/menu-smoke.cjs) passed private rooms, Quick Play, Squads (4 of 16) and Rogues (1 of 32) on both builds. The first full-tree attempt timed out waiting for the guest to see the roster lock. An unchanged retry passed. Investigate that intermittent failure before making the check a release gate.
- All 11 JavaScript scenario suites passed. The [decision runner](../tests/outbreak/blackwood-decisions/run.py) matched 24,000 traces.
- Five of six Python test files passed on clean main. [Supply checks](../web/solo/checkpoint_supplies_test.py) counted 148 items against 102 expected and found six rifles against four at hubs. Reconcile ordinary pickups, reserved caches and shotguns separately.
- Eight of nine `source/tests/solo*.cpp` programs passed. [The pact test](../source/tests/solo_pacts.cpp) expects 33 players and uses slot 32. [Solo](../source/src/solopacts.h) now allows 32 total, indexed 0–31. The local Rogues lobby independently allows 33. Document the intended distinction or align it before sharing rosters.
