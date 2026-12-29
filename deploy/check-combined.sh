#!/usr/bin/env bash
# Run only on a test machine. This deliberately restarts both child processes.
set -euo pipefail
cd "$(dirname "$0")/.."
export COMPOSE_PROJECT_NAME="outbreak-check-$$" SOURCE_REVISION="$(git rev-parse HEAD)"
sh deploy/combined/context.sh | cmp - deploy/combined/Dockerfile.dockerignore
docker compose config --quiet
scratch=$(mktemp -d)
cleanup() {
    rm -rf -- "$scratch"
    docker compose logs --tail=30
    docker compose down
}
trap cleanup EXIT
docker compose up --build --wait --wait-timeout 90
id=$(docker compose ps -q player)
docker exec "$id" sh -ec '
    test "$(id -u)" = 10001
    test -s /srv/game.data && test -s /srv/coop.js && test -s /app/services/match/engine.wasm
    test -s /app/web/transport/vendor/ws-8.21.0/LICENSE
    test ! -e /srv/lobby.js && test ! -e /srv/services && test ! -e /app/source
    grep -qi "0100007F:1F91 " /proc/net/tcp
    ! grep -qi "00000000:1F91 " /proc/net/tcp'
base=http://127.0.0.1:10000
curl -fsSI "$base/game.wasm" | grep -i 'content-type: application/wasm'
curl -fsSI "$base/online/v1/status" | grep -i 'x-outbreak-match: 1'
docker exec -i "$id" node - < tests/online/recovery.cjs
node tests/online/round.cjs "$base/" 3 &
rounds=$!
sleep 5
curl -fsS --compressed "$base/game.data" -o /dev/null
docker stats --no-stream --format 'During three matches: {{.MemUsage}}' "$id"
wait "$rounds"
for file in engine.cjs engine.wasm; do
    docker cp "$id:/app/services/match/$file" "$scratch/"
done
OUTBREAK_ENGINE="$scratch/engine.cjs" ./tests/online/check.sh
docker compose stop -t 10
test "$(docker inspect -f '{{.State.ExitCode}}' "$id")" = 0
docker compose up --wait --wait-timeout 60
curl -fsSI "$base/healthz" | grep -i 'x-outbreak-match: 1'
