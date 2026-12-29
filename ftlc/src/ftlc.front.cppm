// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

// ftlc.front: parsing, semantic analysis and lowering to the IR.
export module ftlc.front;

export import ftlc.ir;
export import :ast;
export import :att_asm;
export import :conversion_sequence;
export import :derive;
export import :emit;
export import :ldouble;
export import :load;
export import :lower;
export import :parser;
export import :parser_impl;
export import :sema_deduce;
