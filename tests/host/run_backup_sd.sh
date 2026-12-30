#!/usr/bin/env bash
# Requires the host build of the static cryptography library.
set -euo pipefail
cd "$(dirname "$0")/../.."
host_crypto="${1:?supply the path to the host libmbedcrypto.a}"
out="$(mktemp -d)"
trap 'rm -f -- "$out/test-sd" && rmdir "$out"' EXIT
"${CXX:-g++}" -std=c++17 -Wall -Wextra -Werror -pedantic -g \
  -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer \
  -DJACCE_BACKUP_SD_ROOT='"sd"' -I"$IDF_PATH/components/mbedtls/mbedtls/include" \
  src/boards/tdeckmax/app/BackupSD.cpp tests/host/test_backup_sd.cpp \
  "$host_crypto" -o "$out/test-sd"
"$out/test-sd"
