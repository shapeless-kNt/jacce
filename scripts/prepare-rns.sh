#!/usr/bin/env bash
# Accept only the pinned tree plus the exact board routing patch.
set -euo pipefail
repo="$(cd "$(dirname "$0")/.." && pwd -P)"
patch="$repo/protocol/patches/rns-interface-routing.patch"
cd "$repo/third_party/rsReticulumLite"
test "$(git rev-parse HEAD)" = cc28bcf0a51d1eb17bad1932afdba58d70db4542
git diff --cached --quiet HEAD
test -z "$(git ls-files --others --exclude-standard)"
if git diff --quiet HEAD; then
    git apply --check "$patch"
    git apply "$patch"
fi
expected="$(mktemp -d)"
trap 'rm -f -- "$expected/index"; rmdir -- "$expected"' EXIT
export GIT_INDEX_FILE="$expected/index"
git read-tree HEAD
git apply --cached "$patch"
git diff --quiet || { echo "Unexpected changes in rsReticulumLite" >&2; exit 1; }
