#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../.."
scratch=$(mktemp -d)
trap 'rm -rf -- "$scratch"' EXIT
export OUTBREAK_ARENA="$scratch/arena.json"
python3 -B -m services.match.arena "$OUTBREAK_ARENA"
node --test tests/online/*.test.cjs
