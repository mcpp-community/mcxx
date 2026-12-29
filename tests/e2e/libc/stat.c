// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

// The file type predicates are macros in POSIX: code asks before it writes its own.
#include <stdio.h>
#include <sys/stat.h>

#ifndef S_ISREG
#define S_ISREG(m) (((m) & S_IFMT) == 1)
#endif
#ifndef S_ISDIR
#error "S_ISDIR is not a macro"
#endif

int main(void) {
    struct stat st;
    if (stat(".", &st) != 0) return 1;
    printf("%d %d %d %d\n", S_ISDIR(st.st_mode) != 0, S_ISREG(st.st_mode) != 0, S_ISLNK(st.st_mode) != 0,
           S_ISCHR(st.st_mode) != 0);
    printf("%d %d %d\n", S_ISBLK(st.st_mode) != 0, S_ISFIFO(st.st_mode) != 0, S_ISSOCK(st.st_mode) != 0);
    return 0;
}
