// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.

// The plugins built into this ftlc (plugins/build.sh): the files ftlc_plugins.inc includes. They are compiled
// here, as an importer of the compiler's modules.
#include "plugin/macros.h"

#if defined(FTLC_PLUGINS)
import std.compat;
import ftlc.front;

#include "ftlc_plugins.inc"
#endif
