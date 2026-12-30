# Faster rebuilds

An object holds no machine code, so the link compiles the whole program. These keep what follows an edit short.
The program built is the same bytes with or without them.

## Link output cache

A link of object files keeps its last two outputs, and writes one again when the objects changed only where the
program reads no position: in comments, and in indentation and empty lines after the last line that `__LINE__`,
`std::source_location` or the like reads in that file. So a comment edit under a build system ends in a link of some
milliseconds. With `-g`, `-fsanitize` or a diagnostic from the link, the objects have to be the same bytes. It does
not apply to `-MD`, `-v` or `--plugin-out`. `FTLC_CACHE=0` or `--cache=off` turns it off, and `--cache=stats` shows
what it holds.

## Deferred checks

A build checks each file when `-c` compiles it, then parses all of them again at the link. `-c` can leave the check
to the link:

```sh
mcxx -fdefer-check -c app.cpp        # preprocess only: writes the object, the .d file and the compiled interface
mcxx -fdefer-check=fast -c app.cpp   # and do not check it by itself at the link either
```

With `-fdefer-check` the link checks each such file by itself, several at once, so it accepts and rejects what `-c`
would have, and a file that passed is not checked again until something its check reads changes. The link writes
nothing unless they all pass, and errors and warnings come from the link.

With `-fdefer-check=fast` a file is only checked as part of the program. That is faster, but what another file happens
to supply goes unreported: a declaration whose `#include` this file lacks, or the definition of a class it only
declares. `FTLC_ACCEL=off` turns deferred checks off.

## Resident link

On Linux, `FTLC_RESIDENT=1` speeds up the link that follows an edit. A link that finds a file changed since the last
link of the same command leaves a process behind, which holds what was parsed before that file. The next such link
hands itself to it, and parses only from there on. A change in an earlier file, a header of one, a flag, an `FTLC_`
variable or the compiler, and any error, make the link run as a whole.

The process keeps the parsed program in memory (0.8 GB for mcxx's own sources). It exits after
`FTLC_RESIDENT_TIMEOUT` seconds (600) without a link. `FTLC_RESIDENT_LOG=<file>` records what it did and why a link
ran as a whole.
