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
bash web/solo/compile.sh "$scratch"
python3 -B web/solo/export_site.py "$scratch" "$output"
