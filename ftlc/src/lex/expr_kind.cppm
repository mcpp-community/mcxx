// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.

export module ftlc.lex:expr_kind;

import std.compat;
import :lexer;

export extern "C++" {

// Expression kinds. The preprocessor evaluates #if with them too, so they sit below the AST.

namespace Ftl {

enum class ExprKind : u8 {
    Int, Float, Str, Var, FuncRef,
    Neg, BitNot, LogNot, Deref, AddrOf,
    Add, Sub, Mul, Div, Rem, Shl, Shr, BitAnd, BitOr, BitXor,
    Eq, Ne, Lt, Le, Gt, Ge, LogAnd, LogOr,
    Assign, Cond, Call, Cast, Comma, Member,
    PreInc, PostInc,
    Syscall, Sqrt,
    Fma,
    FRound,
    InitList,
    Desig,
    StmtExpr,
    Ovf,
};
inline int binary_precedence(Tok k, ExprKind& op) {
    switch (k) {
        case Tok::PipePipe: op = ExprKind::LogOr; return 1;
        case Tok::AmpAmp: op = ExprKind::LogAnd; return 2;
        case Tok::Pipe: op = ExprKind::BitOr; return 3;
        case Tok::Caret: op = ExprKind::BitXor; return 4;
        case Tok::Amp: op = ExprKind::BitAnd; return 5;
        case Tok::EqEq: op = ExprKind::Eq; return 6;
        case Tok::Ne: op = ExprKind::Ne; return 6;
        case Tok::Lt: op = ExprKind::Lt; return 7;
        case Tok::Gt: op = ExprKind::Gt; return 7;
        case Tok::Le: op = ExprKind::Le; return 7;
        case Tok::Ge: op = ExprKind::Ge; return 7;
        case Tok::Shl: op = ExprKind::Shl; return 8;
        case Tok::Shr: op = ExprKind::Shr; return 8;
        case Tok::Plus: op = ExprKind::Add; return 9;
        case Tok::Minus: op = ExprKind::Sub; return 9;
        case Tok::Star: op = ExprKind::Mul; return 10;
        case Tok::Slash: op = ExprKind::Div; return 10;
        case Tok::Percent: op = ExprKind::Rem; return 10;
        default: return -1;
    }
}

}

}  // extern "C++"
