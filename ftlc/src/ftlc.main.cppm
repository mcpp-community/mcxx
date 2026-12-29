// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

// ftlc.main: the upstream compiler as a module, for a program to run.
export module ftlc.main;

import ftlc.driver;

export namespace ftlc {
int main(int argc, char** argv) { return ftlc_main(argc, argv); }  // driver/main.cpp
}
