# Outbreak packaging

Run from the repository root. These commands build locally. No registry publication, Render sync or deployment is required.

| Target | Command | Contents |
| --- | --- | --- |
| Local development | `./play-browser.sh --no-open` | Blackwood and Desert, previews, diagnostics, local room prototype |
| Player directory | `./deploy/build-client.sh` | Fresh Blackwood CPU site in `deploy/out/site` |
| Player image | `docker build -f deploy/client/Dockerfile -t outbreak-player .` | Emscripten builder and non-root Caddy runtime |
| Match image | `docker build -f deploy/match/Dockerfile -t outbreak-match .` | Private Highway Gate simulation and matchmaking |
| Both services | `docker compose up --build` | Player and match server at [one local URL](http://127.0.0.1:10000/) |
| Native image | `docker build -f deploy/server/Dockerfile -t outbreak-native .` | Private two-client Desert Teams test host |

## Local and static builds

The [shared compiler](../web/solo/compile.sh) uses Bash, Git, Python 3.10+ and Emscripten 7.0.0. It can download missing tools and ports. The launcher reuses `outbreak-browser/solo-7` under `XDG_CACHE_HOME` or `~/.cache`. The player build uses scratch space and refuses to overwrite an existing destination. Pass a fresh directory as its first argument to rebuild. Preview the default export with `python3 -m http.server 8080 --bind 127.0.0.1 --directory deploy/out/site`.

The [asset profiles](../assets/manifests/) control the embedded pack. The [site routes](../web/solo/site_files.py) determine the files surrounding it. Serve only the completed export. Include the notices and review [credits](../docs/package_copyrights.txt), [player models](../packages/models/playermodels/license.txt), [weapons](../packages/models/weapons/license.txt), [radar console](../packages/models/mapmodels/toca/license.txt), [siren props](../packages/models/mapmodels/cleaner/license.txt) and derived media for distribution rights before publishing.

## Image checks

Docker BuildKit uses the Dockerfile-specific context rules in [client](client/Dockerfile.dockerignore), [match](match/Dockerfile.dockerignore) and [server](server/Dockerfile.dockerignore). Keep the repository root as context. The root ignore file denies all files for unconfigured builds. Pass a non-secret `--build-arg SOURCE_REVISION="$(git rev-parse HEAD)"` for version stamps in the client. The runtime serves HTTP on `0.0.0.0:$PORT` (default 10000), with `/healthz` and Wasm MIME handling. To preview it on the local machine, run

```sh
docker run --rm -e PORT=8080 -p 127.0.0.1:8080:8080 outbreak-player
```

Run the same isolated checks as [CI](../.github/workflows/outbreak.yml) with a working Docker daemon.

```sh
./deploy/check-images.sh client
./deploy/check-images.sh match
./deploy/check-images.sh server
```

The [native entry point](server/start-server.sh) binds ENet to loopback UDP 29863 inside its own container. It reads the [private profile](../config/outbreak-teams-server.cfg) and [map rotation](server/maprot.cfg). Missing previous player history on first boot is expected. It should stay LAN-only with one loaded map, writable demo, log, config and private directories, and stop on SIGINT. Keep its ports private. Its simulation is separate from the browser game.

## Connect the existing Render web service

1. Create one [private service](https://render.com/docs/private-services) for the match image from this repository, in the same workspace and region as the player. Choose Docker, repository root context, `./deploy/match/Dockerfile`, `PORT=8081` and one instance. The example selects a paid Starter instance. No disk or database is needed.
2. Once the private service is ready, copy its internal address from Render. Set `MATCH_UPSTREAM` on the **existing** web service to that hostname and port, for example `outbreak-match-abcd:8081`. Omit the scheme and path. Keep the player's Dockerfile at `./deploy/client/Dockerfile` with repository root context and health check `/healthz`.
3. Deploy the matching player revision when ready. Verify `/healthz` on the public URL, then check that `HEAD /online/v1/status` returns 200 and `X-Outbreak-Match: 1`. Both browsers use the same HTTPS address. [Caddy](client/Caddyfile) forwards [WebSockets](https://render.com/docs/websocket) over the [private network](https://render.com/docs/private-network). No second public hostname or browser-facing game port is needed.
4. Test a [private invitation and Quick Play](../docs/player-menu-and-online.md) from separate networks. The match service holds rooms in memory. Plan updates between rounds. To return to CPU-only play, remove `MATCH_UPSTREAM` from the player and restart it.

For a fresh environment, [render.example.yaml](render.example.yaml) defines both services and wires the internal address automatically. It disables subsequent auto-deploys. Importing it can provision and deploy new services, including a second public site if you already have one. Keep the legacy Desert test server separate.

Run `docker compose up --build --wait` locally, then `node tests/online/round.cjs` to exercise the complete path through Caddy. Only the player binds a host port, on loopback. Use `docker compose down` to stop both.
