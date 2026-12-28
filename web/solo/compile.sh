#!/usr/bin/env bash
# Shared by the local launcher and the static package build.
set -euo pipefail
cd "$(dirname "$0")/../.."
cache="${XDG_CACHE_HOME:-$HOME/.cache}/outbreak-browser"
sdk="$cache/emsdk"
build="${1:?expected a build directory}"
mkdir -p "$cache"
if ! command -v python3 >/dev/null || ! command -v git >/dev/null; then
    echo "Install Python 3 and Git first (on macOS use xcode-select --install)." >&2
    exit 1
fi
if ! python3 -c 'import sys; sys.exit(sys.version_info < (3, 10))'; then
    echo "Use Python 3.10 or newer. On macOS with Homebrew, run brew install python." >&2
    exit 1
fi
if ! python3 -B -m web.solo.build "$build" --profile "${2:-local}" --current; then
    if ! command -v em++ >/dev/null || ! em++ --version | grep -q ' 7\.0\.0 '; then
        echo "Preparing Emscripten 7.0.0 in $sdk for the local browser build."
        revision=99c1928d46a29232be300eb18ebe8b3a8069b414
        if [ ! -d "$sdk/.git" ]; then git init -q "$sdk"; fi
        if [ ! -x "$sdk/emsdk" ]; then
            git -C "$sdk" fetch --depth 1 https://github.com/emscripten-core/emsdk.git "$revision"
            git -C "$sdk" checkout -q --detach "$revision"
        fi
        if [ ! -f "$sdk/.emscripten" ] || [ ! -x "$sdk/upstream/emscripten/em++" ]; then
            "$sdk/emsdk" install 7.0.0
            "$sdk/emsdk" activate 7.0.0
        fi
        set +u
        source "$sdk/emsdk_env.sh" >/dev/null
        set -u
    fi
    python3 -B -m web.solo.build "$build" --profile "${2:-local}"
fi
