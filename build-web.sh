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

# Name the files by their content, so browsers never mix old and new ones.
cd dist
version=$(cat index.js index.wasm style.css ui.js icon.png | sha256sum | cut -c1-10)
sed -i -E "s/(index\.js|style\.css|ui\.js|icon\.png)(\?v=[0-9a-f]+)?/\1?v=$version/g" index.html

# Apps that show link previews need full addresses.
if [[ -n "${VERCEL_PROJECT_PRODUCTION_URL:-}" ]]; then
  site="https://$VERCEL_PROJECT_PRODUCTION_URL/"
  sed -i -E "s#^<meta property=\"og:image\" .*#<meta property=\"og:image\" content=\"${site}preview.jpg\">#
    s#^<meta property=\"og:url\" .*#<meta property=\"og:url\" content=\"$site\">#" index.html
fi
