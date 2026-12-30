#!/bin/sh
# Apache License 2.0, see LICENSE-APACHE
# Copyright (c) 2026 mcpp-community

# tools/selfhost.sh [SEED]: mcxx builds itself with mcpp, three times over, and stages 2 and 3 must be the same
# bytes. SEED is a compiler that compiles C++ modules; without one, mcpp builds it with LLVM first. The work goes to
# $OUT (default: build/selfhost); it needs mcpp.
set -e
top=$(cd "$(dirname "$0")/.." && pwd)
out=${OUT:-$top/build/selfhost}
seed=${1-}
[ -z "$seed" ] || seed=$(cd "$(dirname "$seed")" && pwd)/$(basename "$seed")

# Every stage builds the same copy of the sources, at the same path, from nothing.
rm -rf "$out" && mkdir -p "$out/tree"
cp -r "$top/src" "$top/ftlc" "$top/modules" "$top/tools" "$top/mcpp.toml" "$top/build.mcpp" "$out/tree"
rm -rf "$out"/tree/tools/*/target
export FTLC_NOCACHE=1

# build TOOLCHAIN NAME: mcpp builds the copy with TOOLCHAIN into $out/NAME.
build() {
    rm -rf "$out"/tree/target "$out"/tree/tools/*/target
    (cd "$out/tree" && MCPP_TOOLCHAIN=$1 mcpp build --release --cache off)
    # mcpp 2026.12.29 keeps a second copy under target/.build.
    cp "$(find "$out/tree/target" -type f -path '*/bin/mcxx' -not -path '*/target/.build/*')" "$out/$2"
}

if [ -z "$seed" ]; then
    build "${SEED_TOOLCHAIN:-llvm@23.1.6}" stage0
    seed=$out/stage0
fi
for stage in 1 2 3; do
    rm -rf "$out/toolchain"
    "$top/tools/toolchain.py" "$seed" "$out/toolchain"
    build "path:$out/toolchain" "stage$stage"
    seed=$out/stage$stage
done
cmp "$out/stage2" "$out/stage3"
echo "selfhost: $out/stage2 and stage3 are the same bytes"
