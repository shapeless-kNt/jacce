#!/usr/bin/env bash
# Use the host build of the same Mbed TLS sources as the device.
set -euo pipefail
cd "$(dirname "$0")/../../.."
library="${1:?pass host libmbedcrypto.a}"
littlefs="${2:?pass the project LittleFS src/littlefs directory}"
out="$(mktemp -d)"
trap 'rm -f -- "$out/roundtrip" "$out/lfs.o" "$out/lfs_util.o" && rmdir "$out"' EXIT
for unit in lfs lfs_util; do
  "${CC:-gcc}" -std=c11 -g -O1 -fsanitize=address,undefined -fno-sanitize-recover=all \
    -fno-omit-frame-pointer -c "$littlefs/$unit.c" -o "$out/$unit.o"
done
"${CXX:-g++}" -std=c++17 -Wall -Wextra -Werror -pedantic -g -O1 \
  -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer \
  -DJACCE_BACKUP_SD_ROOT='"sd"' -I"$IDF_PATH/components/mbedtls/mbedtls/include" \
  -Itests/host/backup -Isrc/boards/tdeckmax/app -Isrc/ui -Isrc \
  -I"$littlefs" src/boards/tdeckmax/app/BackupSD.cpp tests/host/backup/roundtrip.cpp \
  "$out/lfs.o" "$out/lfs_util.o" "$library" -o "$out/roundtrip"
"$out/roundtrip"
