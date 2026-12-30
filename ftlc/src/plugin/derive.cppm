// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.

export module ftlc.front:derive;

import std.compat;
import ftlc.lex;

export extern "C++" {

namespace Ftl {

bool has_plugin_attribute(const Vec<Token>& t, usize from, usize to);
usize split_plugin_attributes(Vec<Token>& t, usize i, usize j, Vec<Token>& kept);
void unknown_attribute_namespaces(const Vec<Token>& t, usize from, usize to);
void plugin_attributes(LexResult& lx, usize from);

}

}  // extern "C++"
