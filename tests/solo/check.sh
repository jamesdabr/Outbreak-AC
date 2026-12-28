#!/usr/bin/env bash
# Fast regression checks use local tools only. Browser testing is a separate step.
set -euo pipefail
cd "$(dirname "$0")/../.."
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
python3 -B -m unittest discover -s tests/solo -p '*_test.py'
for suite in tests/solo/*-scenarios.cjs; do
    node "$suite"
done
for test in source/tests/solo*.cpp; do
    "${CXX:-g++}" -std=c++11 "$test" -o "$tmp/test"
    "$tmp/test"
done
python3 -B tests/outbreak/blackwood-decisions/run.py
