// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.

// Keywords and the names the front end knows in advance.
#pragma once

#define FTL_KEYWORDS(X)                                                                       \
    X(Int, "int") X(Long, "long") X(Short, "short") X(Char, "char") X(Bool, "bool")           \
    X(Bool2, "_Bool") X(Void, "void") X(Unsigned, "unsigned") X(Signed, "signed")             \
    X(Double, "double") X(Float, "float") X(Const, "const") X(Static, "static")               \
    X(Extern, "extern") X(Inline, "inline") X(Volatile, "volatile") X(Register, "register")   \
    X(Constexpr, "constexpr") X(If, "if") X(Else, "else") X(While, "while") X(For, "for")     \
    X(Do, "do") X(Return, "return") X(Break, "break") X(Continue, "continue")                 \
    X(Struct, "struct") X(Sizeof, "sizeof") X(True, "true") X(False, "false")                 \
    X(Using, "using") X(Namespace, "namespace") X(Auto, "auto") X(Typedef, "typedef")         \
    X(Switch, "switch") X(Case, "case") X(Default, "default") X(Enum, "enum") X(Goto, "goto") \
    X(Nullptr, "nullptr") X(Template, "template") X(Typename, "typename") X(Class, "class")   \
    X(Noexcept, "noexcept")
#define FTL_KNOWN_SYMS(X, K) \
    X(_Alignas, S) X(alignas, S) X(alignof, 0) X(__asm, T) X(__asm__, T) X(asm, T) X(_Atomic, S)                   \
    X(__attribute__, 0) X(__auto_type, S) X(__base, 0) X(__bf16, SE) X(bind, 0) X(_BitInt, S) X(catch, 0)        \
    X(_Complex, S) X(__complex__, S) X(complex, S) X(concept, 0) X(const_cast, 0) X(consteval, S)     \
    X(contract_assert, T) X(handle_contract_violation, 0) X(post, 0) X(pre, 0) \
    X(constinit, S) X(copyable_function, SE) X(decltype, SE) X(delete, E) X(dynamic_cast, 0) X(explicit, S)        \
    X(final, 0) X(_Float128, SE) X(__float128, SE) X(_Float16, SE) X(_Float32, SE) X(_Float32x, SE) X(_Float64, SE)  \
    X(_Float64x, SE) X(friend, S) X(__ftl_ld, 0) X(__ftl_f128, 0) X(__ftl_f16, 0) X(__ftl_bf16, 0)                     \
    X(__ftl_cleanup, S) X(__ftl_cplx, 0) X(__ftl_cplxf, 0) X(__ftl_cplxf128, 0) X(__ftl_cplxf16, 0)     \
    X(__ftl_cplxbf16, 0) X(__ftl_gvec, 0)                    \
    X(__ftl_gvec_size, S) X(__ftl_i128, 0) X(__ftl_mode, S) X(__ftl_no_unique_address, 0)       \
    X(__ftl_packed, S) X(__ftl_packed_field, S) X(__ftl_u128, 0)           \
    X(__ftl_vector_size, S) X(function, SE) X(get, 0) X(hooks, 0) X(__imag__, 0) X(_Imaginary, S)   \
    X(__int128, SE) X(__int128_t, SE) X(int16_t, F) X(int32_t, F) X(int64_t, F)        \
    X(int8_t, F) X(ios, E) X(ios_base, E)       \
    X(move_only_function, SE) X(mutable, S) X(new, E) X(_Noreturn, S) X(npos, 0) X(numbers, E)        \
    X(operator, E) X(override, 0) X(partial_ordering, S) X(private, 0) X(protected, 0) X(ptrdiff_t, F)             \
    X(public, 0) X(ranges, E) X(__real__, 0) X(reinterpret_cast, 0) X(requires, E) X(__restrict, S)    \
    X(size_t, F) X(_Static_assert, T) X(static_assert, T) X(static_cast, 0) X(std, 0) X(strong_ordering, S)        \
    X(this, 0) X(__thread, S) X(_Thread_local, S) X(thread_local, S) X(throw, E) X(to, 0) X(try, T) X(__typeof, S) \
    X(__typeof__, S) X(typeof, S) X(typeof_unqual, S) X(__uint128_t, SE) X(uint16_t, F) X(uint32_t, F)             \
    X(uint64_t, F) X(uint8_t, F) X(__underlying_type, S) X(union, S) X(value, 0) X(views, E) X(virtual, S)         \
    X(__volatile__, 0) X(weak_ordering, S) K(dtor, "~") K(operator_call, "operator()") K(assign, "operator=")
