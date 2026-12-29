#!/usr/bin/env bash
# Build outside the local Solo cache. Never run the browser or an HTTP server.
set -euo pipefail
cd "$(dirname "$0")/.."
output="${1:-deploy/out/site}"
if [[ $# -gt 1 || -e "$output" || -L "$output" ]]; then
    echo "Usage: $0 [new site directory] (destination must not already exist)" >&2
    exit 1
fi
scratch="$(mktemp -d "${TMPDIR:-/tmp}/outbreak-client.XXXXXXXX")"
trap 'rm -rf -- "$scratch"' EXIT
bash web/solo/compile.sh "$scratch" player
python3 -B -m web.solo.export_site "$scratch" "$output"
# The combined image can reuse all common engine objects from the player build.
if [[ -n "${OUTBREAK_ENGINE_OUT:-}" ]]; then
    python3 -B -m services.match.build "$scratch"
    mkdir -p "$OUTBREAK_ENGINE_OUT"
    cp "$scratch"/engine.{cjs,wasm} "$OUTBREAK_ENGINE_OUT/"
fi
