#!/bin/sh
# Apache License 2.0, see LICENSE-APACHE
# Copyright (c) 2026 mcpp-community

# tools/sources.sh [lex]: FTLC's translation units, in the order that keeps a build reproducible. With `lex`, only
# those of the lexer and the layers below it, which ftlc/src/tools/mkimage.cpp is built with. Paths are relative to the
# top directory; run the compiler there. modules/opt/containers is not among them: it is part of the library that
# user programs are compiled with (ftlc/src/rt/prelude/order.txt), and compiled in here it would link all of std.compat.
cd "$(dirname "$0")/.." || exit 1
case ${1-} in
    '') find src ftlc/src modules -name '*.cpp' -o -name '*.cppm' | grep -v -e '^ftlc/src/tools/' -e '^modules/opt/containers/' ;;
    lex)
        find modules/sys ftlc/src/support ftlc/src/lex -name '*.cpp' -o -name '*.cppm'
        printf '%s\n' modules/accel/modules/line_marks.cppm modules/accel/modules/positions.cppm ftlc/src/ftlc.base.cppm ftlc/src/ftlc.lex.cppm ftlc/src/targets.cppm \
            ftlc/src/plugin/plugin.cppm ftlc/src/plugin/plugin.cpp
        ;;
    *) echo "usage: tools/sources.sh [lex]" >&2; exit 2 ;;
esac | LC_ALL=C sort
