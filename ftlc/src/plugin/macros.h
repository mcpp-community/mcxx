// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.

// How a plugin registers itself.
#pragma once

#define FTLC_PLUGIN_CAT2(a, b) a##b
#define FTLC_PLUGIN_CAT(a, b) FTLC_PLUGIN_CAT2(a, b)
#define FTLC_PLUGIN(...) FTLC_PLUGIN_AT(__COUNTER__, __VA_ARGS__)
#define FTLC_PLUGIN_AT(n, ...)                                                                                 \
    namespace {                                                                                                \
    const Ftl::Plugin::Plugin FTLC_PLUGIN_CAT(ftlc_plugin_, n) = Ftl::Plugin::Plugin __VA_ARGS__;              \
    const Ftl::Plugin::Registrar FTLC_PLUGIN_CAT(ftlc_registrar_, n){FTLC_PLUGIN_CAT(ftlc_plugin_, n)};        \
    }
