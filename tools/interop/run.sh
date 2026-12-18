#!/usr/bin/env bash
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
repo="$(cd "$here/../.." && pwd)"
venv="$here/.venv"
py="$venv/bin/python"

upstream=0
args=()
for a in "$@"; do
    if [ "$a" = "--upstream" ]; then upstream=1; else args+=("$a"); fi
done

if [ ! -x "$py" ]; then
    python3 -m venv "$venv"
    "$venv/bin/pip" install --quiet --upgrade pip
fi
if ! "$py" -I -c 'import RNS, LXMF, sys; sys.exit(not (RNS.__version__ == "1.6.1" and LXMF.__version__ == "1.3.1"))' 2>/dev/null; then
    "$venv/bin/pip" install --quiet --require-virtualenv -r "$here/requirements.txt"
fi

if [ "$upstream" = 1 ]; then
    target="$here/work/target-upstream"
    for crate in rsReticulumLite rsLXMFLite; do
        echo "== cargo test: third_party/$crate"
        if ! out="$(CARGO_TARGET_DIR="$target" cargo +system test --locked --quiet \
                --manifest-path "$repo/third_party/$crate/Cargo.toml" 2>&1)"; then
            echo "$out" | tail -40
            echo "upstream tests failed in third_party/$crate" >&2
            exit 1
        fi
        echo "$out" | grep -E "^test result" | grep -v " 0 passed" || true
    done
    echo "== Resource transfer gate (rsReticulumLite/vectors) against RNS 1.6.1"
    vec="$repo/third_party/rsReticulumLite/vectors"
    CARGO_TARGET_DIR="$target" cargo +system test --locked --quiet \
        --manifest-path "$repo/third_party/rsReticulumLite/Cargo.toml" -p rns-lite-core \
        --test resource_vectors emit_resource_transfer_for_python -- --exact --nocapture 2>/dev/null \
      | "$py" -I -B -c '
import sys, RNS
sys.path.insert(0, sys.argv[1])
import gen_resource_vectors as g; g.TARGET_RNS = RNS.__version__
import verify_rust_resource as v; v.TARGET_RNS = RNS.__version__
sys.exit(v.main())' "$vec"
    echo
fi

[ -f "$repo/third_party/codec2-generated/COMMIT" ] || "$repo/scripts/fetch-codec2.sh"
audio="$here/work/audio-build"
cmake -S "$repo/tests/audio" -B "$audio" -DCMAKE_BUILD_TYPE=Release -DCMAKE_POSITION_INDEPENDENT_CODE=ON >/dev/null
cmake --build "$audio" -j --target jacce_codec2_plain jacce_speech_signal c2enc c2dec >/dev/null
JACCE_AUDIO_LIB_DIR="$audio" cargo +system build --release --locked --quiet --manifest-path "$here/rust/Cargo.toml"

exec "$py" -I -B "$here/interop.py" --rust-bin "$here/rust/target/release/jacce-interop" \
    --c2enc "$audio/upstream/c2enc" --c2dec "$audio/upstream/c2dec" ${args[@]+"${args[@]}"}
