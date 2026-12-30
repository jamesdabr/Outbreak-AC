# Outbreak packaging

Run from the repository root. These commands build locally. No registry publication, Render sync or deployment is required.

| Target | Command | Contents |
| --- | --- | --- |
| Local development | `./play-browser.sh --no-open` | Blackwood and Desert, previews, diagnostics, local room prototype |
| Player directory | `./deploy/build-client.sh` | Fresh Blackwood CPU site in `deploy/out/site` |
| Player image | `docker build -f deploy/client/Dockerfile -t outbreak-player .` | Emscripten builder and non-root Caddy runtime |
| Match image | `docker build -f deploy/match/Dockerfile -t outbreak-match .` | Blackwood server engine, Director and matchmaking |
| Combined image (default) | `docker compose up --build` | Caddy and the match server in one container at [one local URL](http://127.0.0.1:10000/) |
| Separate containers | `docker compose -f compose.split.yaml up --build` | The same game with a private match service |
| Native image | `docker build -f deploy/server/Dockerfile -t outbreak-native .` | Private two-client Desert Teams test host |

## Deploy to the existing Render web service

Use the existing Outbreak Docker web service. The [combined Dockerfile](combined/Dockerfile) packages the player and the authoritative match server in one image. No second service, external match address or additional public port is required.

1. In the Render Dashboard, check the repository is `jamesdabr/Outbreak-AC` on `main`. Use one instance because rooms live in memory.
2. Set **Dockerfile Path** to `./deploy/combined/Dockerfile`, **Docker Build Context** to `.` and **Health Check Path** to `/healthz`. Leave **Root Directory** and the Docker command override blank. Keep the existing public `PORT`.
3. Remove any old `MATCH_UPSTREAM` from the web service. The [launcher](combined/start.cjs) sets it internally, overriding any stale value. Preserve unrelated environment variables.
4. Use **Auto-Deploy → On Commit** for `main`. Push a normal commit without a [skip phrase](https://render.com/docs/deploys#skipping-an-auto-deploy). In **Events**, check that the deployed revision matches the pushed commit and reaches **Live**.
5. Check the public URL. `GET /healthz` and `HEAD /online/v1/status` should both return 200 with `X-Outbreak-Match: 1`. Open **Play online** and test a [private invitation](../docs/player-menu-and-online.md) in a second browser. Verify **Play vs CPU** too.

[Render's Docker settings](https://render.com/docs/docker) apply to the entire web service. [render.example.yaml](render.example.yaml) uses commit-based deploys for a fresh single-service environment. Editing this example does not change a manually configured service. Importing it alongside an existing site can create a duplicate.

### Process and room lifetime

Caddy accepts HTTP and WebSockets on `0.0.0.0:$PORT`. The match server listens only on `127.0.0.1:8081` inside the container, or `8082` when the public port is already `8081`. Caddy forwards the health check to the match process. CPU play can still load if the match process is briefly unavailable.

The gateway holds up to 12 waiting lobbies. It reserves up to three active or loading matches, including at most one match with more than two human players. Each active match runs its own Node worker and WebAssembly simulation inside the existing match process. Keep one instance so invite links and matchmaking use the same memory. These limits are admission rules. Verify CPU, memory, network throughput and round timing on the actual host before raising them.

The launcher restarts a crashed child with increasing delays. Four rapid retries are allowed before it stops the container with an error. On shutdown it gives both processes up to five seconds to exit. Losing the match process drops its in-memory rooms. A Caddy restart interrupts active connections too. Schedule updates between matches.

If the combined deployment fails, restore the previous Dockerfile path and its prior environment settings, then rebuild that revision. The standalone `./deploy/client/Dockerfile` with no `MATCH_UPSTREAM` offers a CPU-only fallback. Keep any existing private service until the migration has been verified.

## Local and static builds

The [shared compiler](../web/solo/compile.sh) uses Bash, Git, Python 3.10+ and Emscripten 7.0.0. It can download missing tools and ports. The launcher reuses `outbreak-browser/solo-7` under `XDG_CACHE_HOME` or `~/.cache`. The player build uses scratch space and refuses to overwrite an existing destination. Pass a fresh directory as its first argument to rebuild. Preview the default export with `python3 -m http.server 8080 --bind 127.0.0.1 --directory deploy/out/site`.

The [asset profiles](../assets/manifests/) control the embedded pack. The [site routes](../web/solo/site_files.py) determine the files surrounding it. Serve only the completed export. Include the notices and review [credits](../docs/package_copyrights.txt), [player models](../packages/models/playermodels/license.txt), [weapons](../packages/models/weapons/license.txt), [radar console](../packages/models/mapmodels/toca/license.txt), [siren props](../packages/models/mapmodels/cleaner/license.txt) and derived media for distribution rights before publishing.

## Image checks

Docker BuildKit uses the Dockerfile-specific context rules in [combined](combined/Dockerfile.dockerignore), [client](client/Dockerfile.dockerignore), [match](match/Dockerfile.dockerignore) and [server](server/Dockerfile.dockerignore). Keep the repository root as context. The root ignore file denies all files for unconfigured builds. Pass a non-secret `--build-arg SOURCE_REVISION="$(git rev-parse HEAD)"` for version stamps in the client. The runtime serves HTTP on `0.0.0.0:$PORT` (default 10000), with `/healthz` and Wasm MIME handling. To preview it on the local machine, run

```sh
docker run --rm -e PORT=8080 -p 127.0.0.1:8080:8080 outbreak-player
```

Run the [CI](../.github/workflows/outbreak.yml) checks with a working Docker daemon. The combined check requires loopback port 10000 to be free. It verifies child recovery, opens three concurrent Blackwood rooms, samples container memory and tests a full stop and restart. The other images run with no network access.

After changing either standalone input list, regenerate the combined list with `sh deploy/combined/context.sh > deploy/combined/Dockerfile.dockerignore`.

```sh
./deploy/check-combined.sh
./deploy/check-images.sh client
./deploy/check-images.sh match
./deploy/check-images.sh server
```

The [native entry point](server/start-server.sh) binds ENet to loopback UDP 29863 inside its own container. It reads the [private profile](../config/outbreak-teams-server.cfg) and [map rotation](server/maprot.cfg). Missing previous player history on first boot is expected. It should stay LAN-only with one loaded map, writable demo, log, config and private directories, and stop on SIGINT. Keep its ports private. Its simulation is separate from the browser game.

## Optional split deployment

1. Create one [private service](https://render.com/docs/private-services) for the match image from this repository, in the same workspace and region as the player. Choose Docker, repository root context, `./deploy/match/Dockerfile`, `PORT=8081` and one instance. The example selects a paid Starter instance. No disk or database is needed.
2. Once the private service is ready, copy its internal address from Render. Set `MATCH_UPSTREAM` on the **existing** web service to that hostname and port, for example `outbreak-match-abcd:8081`. Omit the scheme and path. Keep the player's Dockerfile at `./deploy/client/Dockerfile` with repository root context and health check `/healthz`.
3. Deploy the matching player revision when ready. Verify `/healthz` on the public URL, then check that `HEAD /online/v1/status` returns 200 and `X-Outbreak-Match: 1`. Both browsers use the same HTTPS address. [Caddy](client/Caddyfile) forwards [WebSockets](https://render.com/docs/websocket) over the [private network](https://render.com/docs/private-network). No second public hostname or browser-facing game port is needed.
4. Test a [private invitation and Quick Play](../docs/player-menu-and-online.md) from separate networks. The match service holds rooms in memory. Plan updates between rounds. To return to CPU-only play, remove `MATCH_UPSTREAM` from the player and restart it.

For a fresh split environment, [render.split.example.yaml](render.split.example.yaml) defines both services and wires the internal address automatically. It disables subsequent auto-deploys. Importing it can provision and deploy new services, including a second public site if you already have one. Keep the legacy Desert test server separate.

Run `docker compose -f compose.split.yaml up --build --wait` locally, then `node tests/online/round.cjs` to exercise the complete path through Caddy. Only the player binds a host port, on loopback. Use `docker compose -f compose.split.yaml down` to stop both before switching to the default container.
