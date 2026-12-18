#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p third_party

commit=310777b1c6f1af0bc7c72f5b32f80f6fd9136962
dir=third_party/codec2
if [[ "${1:-}" == "--local-source" ]]; then
    test -f "$dir/src/generate_codebook.c" || { echo "Missing local Codec2 archive" >&2; exit 1; }
    echo "== codec2 local archive (expected $commit)"
elif [[ $# == 0 ]]; then
    [ -d "$dir/.git" ] || git clone -q https://github.com/drowe67/codec2.git "$dir"
    git -C "$dir" fetch -q origin "$commit" 2>/dev/null || true
    git -C "$dir" checkout -q "$commit"
    test "$(git -C "$dir" rev-parse HEAD)" = "$commit" || { echo "!! codec2 is not at $commit" >&2; exit 1; }
    git -C "$dir" diff --quiet HEAD && test -z "$(git -C "$dir" status --porcelain)" \
        || { echo "!! $dir has local changes" >&2; exit 1; }
    echo "== codec2 $commit"
else
    echo "Usage: $0 [--local-source]" >&2; exit 2
fi

gen=third_party/codec2-generated
tmp="$(mktemp -d)"
trap 'rm -rf -- "$tmp"' EXIT
cc -O2 -o "$tmp/generate_codebook" "$dir/src/generate_codebook.c" -lm
mkdir -p "$gen"
cb="$dir/src/codebook"
generate() {
    local out="$1" sym="$2"; shift 2
    "$tmp/generate_codebook" "$sym" "$@" > "$tmp/$out"
    mv "$tmp/$out" "$gen/$out"
}
generate codebook.c               lsp_cb            "$cb"/lsp{1,2,3,4,5,6,7,8,9,10}.txt
generate codebookd.c              lsp_cbd           "$cb"/dlsp{1,2,3,4,5,6,7,8,9,10}.txt
generate codebookjmv.c            lsp_cbjmv         "$cb"/lspjmv{1,2,3}.txt
generate codebookge.c             ge_cb             "$cb"/gecb.txt
generate codebooknewamp1.c        newamp1vq_cb      "$cb"/train_120_{1,2}.txt
generate codebooknewamp1_energy.c newamp1_energy_cb "$cb"/newamp1_energy_q.txt
echo "$commit" > "$gen/COMMIT"
mkdir -p "$gen/codec2"
cat > "$gen/codec2/version.h" <<'EOF'

#ifndef CODEC2_HAVE_VERSION
#define CODEC2_HAVE_VERSION
#define CODEC2_VERSION_MAJOR 1
#define CODEC2_VERSION_MINOR 2

#define CODEC2_VERSION "1.2.0"
#endif
EOF

( cd "$gen" && sha256sum -c --quiet ) <<'EOF'
9d5ed5358afe6d1747d46dbefae878e1e08556aa72db4157fc4a30ea08110ac2  codebook.c
6a2e4d9a4b78e8f8467b206fec1f4ccde830656e97775a4dcd5f5718236bfcca  codebookd.c
628d65ede15926d88c59ca2445345ba338002a89859354fecc154ac39b832eb2  codebookjmv.c
325d5a28c9501a3551cb4e1f00d21bf5edb8773ca57c51b6f235f6382d8ad661  codebookge.c
175d7c072049eea96a669c10932f0315ac67b38c83b7e6a27c53abfb8aa0b18e  codebooknewamp1.c
a63924262d7d70f06bffa5edfd8cac6e334031ada67281597f106601b427ec34  codebooknewamp1_energy.c
EOF
echo "== codec2 codebooks generated in $gen"
