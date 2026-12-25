#!/usr/bin/env bash
# Builds the site on Vercel, whose machines have neither Emscripten nor a recent
# CMake. Run by vercel.json; on your own machine use build-web.sh instead.
set -euo pipefail
cd "$(dirname "$0")"

missing=()
for tool in git make tar xz; do command -v "$tool" >/dev/null || missing+=("$tool"); done
if ((${#missing[@]})); then dnf install -y "${missing[@]}"; fi

tools="$PWD/.toolchain"
mkdir -p "$tools/bin"

# Emscripten needs Python 3.10 or later; the system's own may be older.
if ! python3 -c 'import sys; sys.exit(sys.version_info < (3, 10))' 2>/dev/null; then
  command -v python3.12 >/dev/null || dnf install -y python3.12
  ln -sf "$(command -v python3.12)" "$tools/bin/python3"
fi
export PATH="$tools/bin:$PATH"
EMSDK_PYTHON="$(command -v python3)"
export EMSDK_PYTHON

cmake=cmake-3.31.6-linux-x86_64
if [[ ! -x "$tools/$cmake/bin/cmake" ]]; then
  curl -fsSL --retry 3 -o "$tools/cmake.tar.gz" "https://github.com/Kitware/CMake/releases/download/v3.31.6/$cmake.tar.gz"
  echo "5a1133ff103c71eb5120e2cc3de922733e7d8a26a98ae716397e8676adb367bf  $tools/cmake.tar.gz" | sha256sum --check --quiet
  tar -xzf "$tools/cmake.tar.gz" -C "$tools"
fi
export PATH="$tools/$cmake/bin:$PATH"

export EMSDK="$tools/emsdk"
# Vercel keeps folders named node_modules between builds, and with them bits of an
# earlier download, so look for the tool itself and clear away what is left.
if [[ ! -x "$EMSDK/emsdk" ]]; then
  rm -rf "$EMSDK"
  git clone --quiet --depth 1 --branch 7.0.5 https://github.com/emscripten-core/emsdk.git "$EMSDK"
fi
"$EMSDK/emsdk" install 7.0.5
"$EMSDK/emsdk" activate 7.0.5

./build-web.sh
