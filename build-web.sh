#!/usr/bin/env bash
# Builds the web version into dist/. Needs the Emscripten SDK (EMSDK or ~/emsdk).
set -euo pipefail
cd "$(dirname "$0")"
if ! command -v emcmake >/dev/null; then
  # shellcheck disable=SC1091
  source "${EMSDK:-$HOME/emsdk}/emsdk_env.sh" >/dev/null 2>&1
fi
emcmake cmake -S . -B build-web -DCMAKE_BUILD_TYPE=Release
cmake --build build-web --parallel
