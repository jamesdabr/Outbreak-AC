#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../.."
if [[ -z "${OUTBREAK_ENGINE:-}" ]]; then
    scratch=$(mktemp -d)
    trap 'rm -rf -- "$scratch"' EXIT
    python3 -B -m services.match.build "$scratch"
    export OUTBREAK_ENGINE="$scratch/engine.cjs"
fi
node --test tests/online/*.test.cjs
