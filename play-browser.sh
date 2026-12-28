#!/usr/bin/env bash
# Local browser solo. All generated files and tools stay outside the checkout.
set -euo pipefail
cd "$(dirname "$0")"
cache="${XDG_CACHE_HOME:-$HOME/.cache}/outbreak-browser"
build="$cache/solo-7"
bash web/solo/compile.sh "$build"
exec python3 -B -m tools.local.serve "$build" "$@"
