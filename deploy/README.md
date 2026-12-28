# Outbreak packaging

Run from the repository root. These commands build locally. No registry publication, Render sync or deployment is required.

| Target | Command | Contents |
| --- | --- | --- |
| Local development | `./play-browser.sh --no-open` | Blackwood and Desert, previews, diagnostics, local room prototype |
| Player directory | `./deploy/build-client.sh` | Fresh Blackwood CPU site in `deploy/out/site` |
| Player image | `docker build -f deploy/client/Dockerfile -t outbreak-player .` | Emscripten builder and non-root Caddy runtime |
| Native image | `docker build -f deploy/server/Dockerfile -t outbreak-native .` | Private two-client Desert Teams test host |

## Local and static builds

The [shared compiler](../web/solo/compile.sh) uses Bash, Git, Python 3.10+ and Emscripten 7.0.0. It can download missing tools and ports. The launcher reuses `outbreak-browser/solo-7` under `XDG_CACHE_HOME` or `~/.cache`. The player build uses scratch space and refuses to overwrite an existing destination. Pass a fresh directory as its first argument to rebuild. Preview the default export with `python3 -m http.server 8080 --bind 127.0.0.1 --directory deploy/out/site`.

The [asset profiles](../assets/manifests/) control the embedded pack. The [site routes](../web/solo/site_files.py) determine the files surrounding it. Serve only the completed export. Include the notices and review [credits](../docs/package_copyrights.txt), [player models](../packages/models/playermodels/license.txt), [weapons](../packages/models/weapons/license.txt), [radar console](../packages/models/mapmodels/toca/license.txt), [siren props](../packages/models/mapmodels/cleaner/license.txt) and derived media for distribution rights before publishing.

## Image checks

Docker BuildKit uses the Dockerfile-specific context rules in [client](client/Dockerfile.dockerignore) and [server](server/Dockerfile.dockerignore). Keep the repository root as context. The root ignore file denies all files for unconfigured builds. Pass a non-secret `--build-arg SOURCE_REVISION="$(git rev-parse HEAD)"` for version stamps in the client. The runtime serves HTTP on `0.0.0.0:$PORT` (default 10000), with `/healthz` and Wasm MIME handling. To preview it on the local machine, run

```sh
docker run --rm -e PORT=8080 -p 127.0.0.1:8080:8080 outbreak-player
```

Run the same isolated checks as [CI](../.github/workflows/outbreak.yml) with a working Docker daemon.

```sh
./deploy/check-images.sh client
./deploy/check-images.sh server
```

The [native entry point](server/start-server.sh) binds ENet to loopback UDP 29863 inside its own container. It reads the [private profile](../config/outbreak-teams-server.cfg) and [map rotation](server/maprot.cfg). Missing previous player history on first boot is expected. It should stay LAN-only with one loaded map, writable demo, log, config and private directories, and stop on SIGINT. Keep its ports private. Its simulation is separate from the browser game.

## Render boundary

[render.example.yaml](render.example.yaml) is an optional [Docker service template](https://render.com/docs/docker) for the player only. It disables automatic updates. Importing it can create a public service and run an initial deployment. Keep the template inactive pending distribution review. The native image cannot accept browser sessions. A shared Blackwood host still needs the [multiplayer work](../docs/player-menu-and-online.md), including admission, an HTTP/WebSocket listener and supervised match lifecycle.
