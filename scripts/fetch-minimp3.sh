#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
dest=third_party/minimp3
mkdir -p "$dest"
temp="$(mktemp)"
trap 'rm -f "$temp"' EXIT
curl -fsSL --retry 3 https://raw.githubusercontent.com/lieff/minimp3/1e6bba12c4e0a9dbe6f6df3f2b63948afd408a13/minimp3.h -o "$temp"
printf '%s  %s\n' 4cad6217a2aacbe0a0b3daef92832dc8b3c9157fead653b22d8e725708fb49a1 "$temp" | sha256sum -c -
install -m 644 "$temp" "$dest/minimp3.h"
