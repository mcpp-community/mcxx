# MIT License, see LICENSE
# Copyright (c) 2026 Rysana, Inc.

# Builds ./mcxx-plugins: mcxx with the plugins listed in ftlc/plugins/ftlc_plugins.inc (all eight when it is missing).
# Usage: sh ftlc/plugins/build.sh, from any directory. MCXX names the mcxx to build with (default: mcxx on the PATH).
set -e
mcxx=$(command -v "${MCXX:-mcxx}") || { echo "plugins/build.sh: no mcxx: install it or set MCXX" >&2; exit 1; }
case $mcxx in /*) ;; *) mcxx=$PWD/$mcxx ;; esac
cd "$(dirname "$0")/../.."
top=$PWD flags="-std=c++23 -O3 -DFTL_ARCH_X64 -DFTL_OS_LINUX" memo=  # the target: x86-64 Linux
[ -f ftlc/plugins/ftlc_plugins.inc ] || printf '#include "%s"\n' data/json.cpp data/csv.cpp data/toml.cpp sql/sql.cpp \
    regex/re.cpp si/si.cpp soa/soa.cpp layout/layout.cpp > ftlc/plugins/ftlc_plugins.inc

# The generated sources, as in docs/build.md.
mkdir -p build/gen
"$mcxx" $flags ftlc/src/tools/mkembed.cpp -o build/mkembed && build/mkembed ftlc/src build/gen
"$mcxx" $flags -fmodules -DFTLC_MKIMAGE -Iftlc/src -Ibuild/gen $(tools/sources.sh lex) ftlc/src/tools/mkimage.cpp -o build/mkimage
build/mkimage build/gen/libimage.bin build/gen/libimage_embed.cpp

build() {
    "$mcxx" $flags $memo -fmodules -DFTLC_PLUGINS -Iftlc/src -Iftlc/plugins -Ibuild/gen $(tools/sources.sh) \
        build/gen/runtime_embed.cpp build/gen/libimage_embed.cpp -static -o mcxx-plugins
}

# The precompiled runtime code that makes mcxx fast: a first build without it compiles ftlc/src/tools/train and records
# the code, as in docs/build.md. Done again only when the sources change.
digest=$(cut -d '"' -f 2 build/gen/ftlc_src_digest.h)
if ! grep -q "rtmemo_digest\[\] = \"$digest\"" build/gen/rtmemo.inc 2> /dev/null; then
    build
    rm -rf build/rtmemo && mkdir -p build/rtmemo && n=0
    for f in ftlc/src/tools/train/*.c ftlc/src/tools/train/*.cpp; do
        for o in -O0 -O3; do
            n=$((n + 1)) && mkdir -p "build/rtmemo/$n"
            (cd build/rtmemo && FTLC_RTMEMO_RECORD="$PWD/$n" FTLC_NOCACHE=1 "$top/mcxx-plugins" $o "$top/$f" \
                -o /dev/null)
        done
    done
    build/mkembed --rtmemo build/rtmemo build/gen
fi
memo=-DFTLC_RTMEMO_IMAGE=$(sha256sum build/gen/rtmemo.inc | cut -c1-64)
build
./mcxx-plugins --plugins
