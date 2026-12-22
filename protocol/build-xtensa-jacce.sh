#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
repo="$(cd .. && pwd -P)"
export PATH="$HOME/.cargo/bin:$PATH"

expected_toolchain="rustc 1.95.0-nightly (95e5bda86 2026-04-15) (1.95.0.0)"
ver="$(rustc +esp --version)"
test "$ver" = "$expected_toolchain" || { echo "ERROR: esp toolchain is '$ver', expected '$expected_toolchain'" >&2; exit 1; }

declare -A pins=(
    [rsReticulumLite]=cc28bcf0a51d1eb17bad1932afdba58d70db4542
    [rsLXMFLite]=c1a352b2316b476e21406e64b7564c3d0f0e303e
    [rsReticulum]=184bbfe59f1e089af802df2de706688b82dd49d2
    [rsLXMF]=2520ee1594034ee522f06301670fbe8e5064f28d
)
for name in rsReticulumLite rsLXMFLite rsReticulum rsLXMF; do
    dir="$repo/third_party/$name"
    test -d "$dir/.git" || { echo "ERROR: $dir missing; run scripts/fetch-core-sources.sh" >&2; exit 1; }
    test "$(git -C "$dir" rev-parse HEAD)" = "${pins[$name]}" || { echo "ERROR: $name is not at ${pins[$name]}" >&2; exit 1; }
    if [[ $name == rsReticulumLite ]]; then
        bash "$repo/scripts/prepare-rns.sh"
        continue
    fi
    git -C "$dir" diff --quiet HEAD && test -z "$(git -C "$dir" status --porcelain)" \
        || { echo "ERROR: $name has local changes" >&2; exit 1; }
done
test ! -e "$repo/third_party/rsLXST" || { echo "ERROR: third_party/rsLXST must not exist" >&2; exit 1; }

stage=/tmp/jacce-protocol-xtensa
mkdir "$stage" || { echo "ERROR: $stage exists (concurrent or interrupted build)" >&2; exit 1; }
trap 'rm -f -- "$stage/jacce"; rmdir -- "$stage"' EXIT
ln -s "$repo" "$stage/jacce"
remaps=(
    "--remap-path-prefix=$stage=/jacce"
    "--remap-path-prefix=${CARGO_HOME:-$HOME/.cargo}/registry/src=/cargo/registry/src"
    "--remap-path-prefix=$(rustc +esp --print sysroot)/lib/rustlib/src/rust=/rustc/$(rustc +esp -vV | sed -n 's/^commit-hash: //p')"
)
export CARGO_ENCODED_RUSTFLAGS="$(IFS=$'\x1f'; echo "${remaps[*]}")"

cargo +esp build -p ratspeak-handheld-protocol \
    --manifest-path "$stage/jacce/protocol/Cargo.toml" \
    --profile xtensa \
    --target xtensa-esp32s3-none-elf \
    --no-default-features \
    --features profile-small \
    -Zbuild-std=core,alloc \
    --locked --offline

out=prebuilt/jacce-xtensa-esp32s3/small
mkdir -p "$out"
cp target/xtensa-esp32s3-none-elf/xtensa/libratspeak_protocol.a "$out/"

lxst_hits="$(strings "$out/libratspeak_protocol.a" | grep -ci -E 'lxst_embedded|lxst_codec2|codec2' || true)"
test "$lxst_hits" = "0" || { echo "ERROR: $lxst_hits LXST/Codec2 strings in the archive" >&2; exit 1; }

{
    echo "built-by: protocol/build-xtensa-jacce.sh"
    echo "toolchain: $ver"
    echo "profile: small (features: profile-small; lxst off)"
    for name in rsReticulumLite rsLXMFLite rsReticulum rsLXMF; do
        echo "$name: ${pins[$name]}"
    done
    echo "routing-patch.sha256: $(sha256sum patches/rns-interface-routing.patch | cut -d' ' -f1)"
    echo "lxst-strings: $lxst_hits"
    echo "small.sha256: $(sha256sum "$out/libratspeak_protocol.a" | cut -d' ' -f1)"
} > "$out/../PROVENANCE.txt"
cat "$out/../PROVENANCE.txt"
