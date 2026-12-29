#!/usr/bin/env bash
# No registry push, host networking, published ports or cloud deployment.
set -euo pipefail
cd "$(dirname "$0")/.."
target=${1:?specify client, match or server}
case "$target" in client|match|server) ;; *) exit 2 ;; esac
image="outbreak-$target:check"
docker build --platform linux/amd64 --build-arg SOURCE_REVISION="$(git rev-parse HEAD)" \
    -f "deploy/$target/Dockerfile" -t "$image" .
id=$(docker run -d --network none -e PORT=17945 "$image")
cleanup() {
    docker logs "$id"
    docker rm -f "$id" >/dev/null
}
trap cleanup EXIT
for i in {1..30}; do
    if [[ $target != server ]]; then
        if docker exec "$id" wget -qO- http://127.0.0.1:17945/healthz | grep -qx ok; then break; fi
    else
        if docker logs "$id" 2>&1 | grep -q 'read 1 map rotation entries'; then break; fi
    fi
    sleep 1
done
docker exec "$id" sh -ec 'test "$(id -u)" = 10001 && ! command -v g++'
if [[ $target == client ]]; then
    docker exec "$id" sh -ec '
        cd /srv
        base=http://127.0.0.1:17945
        test "$(wget -qO- "$base/healthz")" = ok
        wget -S -O /dev/null "$base/game.wasm" 2>&1 | grep -i "content-type: application/wasm"
        test -s game.data && test -s notices/enet.txt && test -s coop.js
        if wget -qO- "$base/online/v1/status"; then exit 1; fi
        ! grep -E "id=\"(online|walk|map)\"|lobby.js" index.html
        for file in lobby.js checkpoint.svg desert.jpg game.cpp .git/config; do
            test ! -e "$file"
        done'
elif [[ $target == match ]]; then
    docker exec "$id" sh -ec '
        test "$(wget -qO- http://127.0.0.1:17945/healthz)" = ok
        test "$(wget -qO- http://127.0.0.1:17945/online/v1/status)" = ok
        test -s services/match/engine.wasm && test -s web/transport/vendor/ws-8.21.0/LICENSE
        test ! -e tools && test ! -e packages && test ! -e apps/player/index.html && test ! -e source'
else
    output=$(docker logs "$id" 2>&1)
    grep -q 'LAN-only' <<<"$output"
    grep -q 'added 1 servermaps' <<<"$output"
    grep -q 'read 1 map rotation entries' <<<"$output"
    docker exec "$id" sh -ec '
        test -w logs && test -w config && test -w demo && test -w private
        test ! -e source && test ! -e packages/models
        grep -qi "0100007F:74A7" /proc/net/udp'
fi
docker stop -t 12 "$id" >/dev/null
test "$(docker inspect -f '{{.State.ExitCode}}' "$id")" = 0
