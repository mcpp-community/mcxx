// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.

// The warning list, shared by the diagnostics and the driver's help.
#pragma once

#define FTL_WARNINGS(X) \
    X(UnusedVariable, "unused-variable", WDefault | WAll | WUnused) \
    X(UnusedParameter, "unused-parameter", WExtra | WUnused) \
    X(ReturnType, "return-type", WDefault | WAll) \
    X(Parentheses, "parentheses", WDefault | WAll) \
    X(UnusedResult, "unused-result", WDefault | WAll) \
    X(Deprecated, "deprecated-declarations", WDefault) \
    X(AsmFnPtr, "asm-function-pointer", WDefault) \
    X(Odr, "odr", WDefault) \
    X(ReturnLocalAddr, "return-local-addr", WDefault | WAll) \
    X(Dangling, "dangling", WDefault | WAll) \
    X(IteratorInvalidation, "iterator-invalidation", WDefault | WAll) \
    X(UseAfterMove, "use-after-move", WDefault | WAll) \
    X(UncheckedResult, "unused-result", WAll) \
    X(ResourceCopy, "resource-copy", WDefault | WAll) \
    X(DeleteNonVirtualDtor, "delete-non-virtual-dtor", WDefault | WAll) \
    X(SignCompare, "sign-compare", WAllCxx | WExtraC) \
    X(UnreachableCode, "unreachable-code", WAll) \
    X(UnusedFunction, "unused-function", WAll | WUnused) \
    X(UnusedPrivateField, "unused-private-field", WAll | WUnused) \
    X(Perf, "perf", WPerf) \
    X(Include, "include", WNotEverything) \
    X(Padding, "padding", WAll) \
    X(Attributes, "attributes", WAll) \
    X(EnumCompare, "enum-compare", WDefault | WAll) \
    X(Format, "format", WDefault | WAll) \
    X(Switch, "switch", WDefault | WAll) \
    X(SwitchEnum, "switch-enum", 0) \
    X(UnusedRaii, "unused-raii", WDefault | WAll) \
    X(TypeLimits, "type-limits", WDefault | WAll) \
    X(IntDivision, "int-division", WDefault | WAll) \
    X(SizeofPointer, "sizeof-pointer", WDefault | WAll) \
    X(Reorder, "reorder", WDefault | WAll) \
    X(InfiniteRecursion, "infinite-recursion", WDefault | WAll) \
    X(Uninitialized, "uninitialized", WDefault | WAll) \
    X(JoinableThread, "joinable-thread", WDefault | WAll) \
    X(SelfAssign, "self-assign", WDefault | WAll) \
    X(DuplicatedCond, "duplicated-cond", WDefault | WAll) \
    X(StaticAssertUnchecked, "static-assert-unchecked", WDefault | WAll) \
    X(DuplicatedBranches, "duplicated-branches", WAll) \
    X(RedundantExpr, "redundant-expr", WAll) \
    X(CatchValue, "catch-value", WDefault | WAll | WAllKeepsDefaultForm) \
    X(MissingOverride, "missing-override", WAllCxx) \
    X(VirtualInCtor, "virtual-in-ctor", WDefault | WAll) \
    X(BadComparator, "bad-comparator", WDefault | WAll) \
    X(NoexceptMove, "noexcept-move", WAllCxx) \
    X(RangeLoopCopy, "range-loop-copy", WAllCxx) \
    X(DoubleLookup, "double-lookup", WPerf) \
    X(StringConcatLoop, "string-concat-loop", WPerf) \
    X(PointlessMove, "pointless-move", WPerf) \
    X(TrivialDtor, "trivial-dtor", WPerf) \
    X(ImplicitFallthrough, "implicit-fallthrough", WAll) \
    X(ArrayBounds, "array-bounds", WDefault | WAll) \
    X(ContainerSizeEmpty, "container-size-empty", WAllCxx) \
    X(UseContains, "use-contains", WAllCxx) \
    X(UnusedField, "unused-field", WAll) \
    X(Cpp, "cpp", WDefault | WAll) \
    X(TemplateString, "template-string", WDefault | WAll) \
    X(DeprecatedEnumEnum, "deprecated-enum-enum-conversion", WDefault | WAll) \
    X(DeprecatedEnumFloat, "deprecated-enum-float-conversion", WDefault | WAll) \
    X(ArrayCompare, "array-compare", WDefault | WAll) \
    X(ShiftCountOverflow, "shift-count-overflow", WDefault | WAll) \
    X(ShiftCountNegative, "shift-count-negative", WDefault | WAll) \
    X(FormatSecurity, "format-security", 0) \
    X(WriteStrings, "write-strings", WDefault | WAll) \
    X(FunctionPointerCast, "function-pointer-cast", WDefault | WAll) \
    X(Narrowing, "narrowing", WDefault | WAll) \
    X(DiscardedQualifiers, "discarded-qualifiers", WDefault | WAll) \
    X(PackedBitfieldLayout, "packed-bitfield-layout", WDefault) \
    X(InvalidNumberLiteral, "invalid-number-literal", WDefault) \
    X(InvalidPaste, "invalid-paste", WDefault) \
    X(SwitchNonInteger, "switch-non-integer", WDefault) \
    X(ReadOnlyAssignment, "read-only-assignment", WDefault) \
    X(RvalueRefToLvalue, "rvalue-reference-to-lvalue", WDefault) \
    X(ReorderInitList, "reorder-init-list", WDefault) \
    X(ConstexprOffEnd, "constexpr-off-end", WDefault) \
    X(IncompleteParameter, "incomplete-parameter", WDefault) \
    X(RangeForListDecay, "range-for-list-decay", WDefault) \
    X(IntegerComplex, "integer-complex", WDefault) \
    X(IncompatiblePointerTypes, "incompatible-pointer-types", WDefault | WAll)
#define FTL_DIAG_UNPAREN(...) __VA_ARGS__
