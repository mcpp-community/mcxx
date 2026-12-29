// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.

export module ftlc.ir:util;

import std.compat;
import :builder;
import :cfg;
import :ir;
import :x86_vops;

export extern "C++" {

namespace Ftl::IR {

inline bool is_int_ty(Ty t) { return t == Ty::I8 || t == Ty::I16 || t == Ty::I32 || t == Ty::I64; }
inline Ty int_ty_of_width(i64 w) { return w == 8 ? Ty::I64 : w == 4 ? Ty::I32 : w == 2 ? Ty::I16 : Ty::I8; }
inline i64 word_width(i64 n) { return n >= 8 ? 8 : n >= 4 ? 4 : n >= 2 ? 2 : 1; }

inline bool is_bit_test(const Inst* c) {
    return c->op == Op::And && c->ty == Ty::I64 && c->ops[1]->op == Op::Const && c->ops[1]->imm == 1
        && c->ops[0]->op == Op::Shr && c->ops[0]->ty == Ty::I64 && !c->ops[0]->ops[1]->is_const();
}

inline bool is_pow2(i64 v) { return v > 0 && (v & (v - 1)) == 0; }

inline i64 wrap_to(Ty t, i64 v) {
    return t == Ty::I32 ? i64(i32(v))
        : t == Ty::I16  ? i64(i16(v))
        : t == Ty::I8   ? i64(i8(v))
                        : v;
}

inline usize uses_in(const Block* b, const Inst* v) {
    usize n = 0;
    for (const Inst* u : b->insts)
        for (const Inst* o : u->ops) n += o == v;
    return n;
}
inline usize uses_in(const Function& f, const Inst* v) {
    usize n = 0;
    for (const Block* b : f.blocks) n += uses_in(b, v);
    return n;
}

inline bool pure_call(const Inst* i) {
    return i->op == Op::Call && i->callee && (i->callee->attrs & (FnAttr::Pure | FnAttr::Const))
        && i->callee->ret_ty != Ty::None && i->ty != Ty::None;
}

inline bool readonly_call(const Inst* i) {
    const Function* g = i->op == Op::Call ? i->callee : nullptr;
    return g && !g->writes_other && g->written_params == 0 && !g->reg_ret && g->ret_ty != Ty::None
        && i->ty != Ty::None;
}

inline bool grows_call(const Inst* i) { return i->op == Op::Call && i->callee && i->callee->grows; }

inline bool div_may_trap(const Inst* i) {
    return is_div(i->op) && !(i->ops[1]->is_const() && i->ops[1]->imm != 0 && i->ops[1]->imm != -1);
}
inline bool rounds_by_mode(const Inst* i) {
    static constexpr OpSet rounds_ops{
        Op::FAdd, Op::FSub, Op::FMul, Op::FDiv, Op::FSqrt, Op::FFma, Op::SIToF, Op::UIToF, Op::FTrunc, Op::FRound32};
    if (rounding_math && rounds_ops.has(i->op)) return true;
    return (i->op == Op::VToInt && i->imm >= i64(VToIntKind::CvtSs32)
            && i->imm <= i64(VToIntKind::CvtSd64))
        || (i->op == Op::FRound && (i->imm & 7) == 4);
}

inline bool raises_fp_flag(const Inst* i) {
    static constexpr OpSet raises_ops{Op::FToSI, Op::FLt, Op::FLe, Op::FGt, Op::FGe, Op::FMin, Op::FMax, Op::FExt};
    return rounds_by_mode(i) || raises_ops.has(i->op);
}
inline bool is_pure(Op op) {
    static constexpr OpSet pure_ops{
        Op::Add, Op::Sub, Op::Mul, Op::And, Op::Or, Op::Xor, Op::Shl, Op::Sar, Op::Shr, Op::MulHS, Op::MulHU, Op::Rotl,
        Op::Bswap, Op::Clz, Op::Ctz, Op::Popcnt, Op::Neg, Op::Not, Op::Eq, Op::Ne, Op::Slt, Op::Sle, Op::Sgt, Op::Sge,
        Op::Ult, Op::Ule, Op::Ugt, Op::Uge, Op::FAdd, Op::FSub, Op::FMul, Op::FDiv, Op::FNeg, Op::FSqrt, Op::FFma,
        Op::FMin, Op::FMax, Op::FRound, Op::FAbs, Op::FCopySign, Op::FEq, Op::FNe, Op::FLt, Op::FLe, Op::FGt, Op::FGe,
        Op::SExt, Op::ZExt, Op::Trunc, Op::SExt8, Op::ZExt8, Op::SExt16, Op::ZExt16, Op::SIToF, Op::UIToF, Op::FToSI,
        Op::FRound32, Op::FExt, Op::FTrunc, Op::Bitcast, Op::GlobalAddr, Op::StrAddr, Op::Const, Op::FConst, Op::Select,
        Op::Splat, Op::VOp, Op::VConst, Op::VToInt, Op::GOp, Op::Ovf};
    return pure_ops.has(op);
}
inline bool vectors_free(const Module& m, const Function& f) {
    return (isa_of(m.isa, f) & Avx2) && !(f.raises_isa && !f.target_isa);
}
inline bool needs_cpu_check(const Inst* i, const Module& m, const Function& f) {
    if (i->op == Op::FFma) return !fma_of(m.isa, f);
    bool wide = i->ty == Ty::V256 || i->ty == Ty::V512 || i->mem == Ty::V256 || i->mem == Ty::V512;
    if (!target_has_x86_vector_ops || (i->op != Op::VOp && i->op != Op::GOp && !wide)) return false;
    return !vectors_free(m, f) || (!(isa_of(m.isa, f) & Avx512) && i->op == Op::VOp && (i->imm & vop_evex) != 0);
}

inline void set_form(Inst* i, Op o, InitList<Inst*> ops) {
    set_opcode(i, o);
    set_operands(i, ops);
}
struct AddrTerms {
    Inst* t[3] = {};
    i64 off = 0;
    int n = 0;
    bool ok = true;
    AddrTerms() = default;
    AddrTerms(Inst* a, int depth) { add(a, depth); }
    void add(Inst* a, int depth) {
        if (a->op == Op::Add && a->ty == Ty::I64 && depth > 0) {
            add(a->ops[0], depth - 1), add(a->ops[1], depth - 1);
        } else if (a->is_const()) {
            off += a->imm;
        } else if (n == 3) {
            ok = false;
        } else {
            int k = n++;
            for (; k > 0 && t[k - 1]->id > a->id; --k) t[k] = t[k - 1];
            t[k] = a;
        }
    }
    [[nodiscard]] bool same_terms(const AddrTerms& o) const {
        return ok && o.ok && n == o.n && t[0] == o.t[0] && t[1] == o.t[1] && t[2] == o.t[2];
    }
};
struct Replacer {
    Vec<Inst*> to;
    usize ids;
    explicit Replacer(Function& f) : ids(usize(f.next_id) + 1) {}
    void set(Inst* from, Inst* with) {
        if (to.empty()) {
            to.reserve(ids + ids / 4 + 64);
            to.assign(ids, nullptr);
        }
        if (usize(from->id) >= to.size()) to.resize(usize(from->id) + 1, nullptr);
        to[from->id] = with;
    }
    [[gnu::always_inline]] Inst* resolve(Inst* v) {
        while (usize(v->id) < to.size() && to[v->id]) v = to[v->id];
        return v;
    }
    [[gnu::always_inline]] void resolve_ops(Inst* i) {
        Inst* const* t = to.data();
        usize n = to.size();
        bool any = false;
        for (Inst*& o : i->ops) {
            usize id = usize(o->id);
            if (id >= n || !t[id]) continue;
            Inst* r = t[id];
            while (usize(r->id) < n && t[r->id]) r = t[r->id];
            o = r, any = true;
        }
        if (any) touch(i);
    }
    bool apply(Function& f, bool drop = false) {
        if (to.empty()) {
            if (drop) drop_dead(f);
            return false;
        }
        bool any = false;
        if (to.size() < usize(f.next_id)) to.resize(usize(f.next_id), nullptr);
        Inst* const* t = to.data();
        for (Block* b : f.blocks) {
            usize n = b->insts.size(), k = 0;
            for (; k < n; ++k) {
                Inst* i = b->insts[k];
                if (drop && i->dead) break;
                resolve_all(f, t, i, any);
            }
            if (k < n)
                b->edit_insts([&](Vec<Inst*>& v) {
                    usize w = k;
                    for (usize j = k + 1; j < n; ++j)
                        if (Inst* i = v[j]; !i->dead) v[w++] = i, resolve_all(f, t, i, any);
                    v.resize(w);
                });
        }
        return any;
    }
    [[gnu::always_inline]] static void resolve_all(Function& f, Inst* const* t, Inst* i, bool& any) {
        for (Inst*& o : i->ops) {
#ifdef FTL_CHECKED
            if (o->id >= f.next_id)
                fatal("internal: replace: %s %%%d uses %%%d, not an id of the function", f.name.c_str(), i->id, o->id);
#endif
            Inst* r = t[o->id];
            if (!r) [[likely]] continue;
            while (t[r->id]) r = t[r->id];
            o = r;
            f.stamp(i), any = true;
        }
    }
};

inline void become_const(Inst* i, i64 v) {
    i->op = Op::Const;
    i->imm = v;
    i->ops.clear();
    touch(i);
}
inline void become_fconst(Inst* i, f64 v) {
    i->op = Op::FConst;
    i->fimm = v;
    i->ops.clear();
    touch(i);
}

inline bool same_value(const Inst* a, const Inst* b) {
    return a == b || (a->is_const() && b->is_const() && a->ty == b->ty && a->imm == b->imm);
}

inline bool compares_pair(const Inst* c, const Inst* x, const Inst* y) {
    const Inst* work[4] = {c};
    usize n = 1;
    for (usize w = 0; w < n; ++w) {
        const Inst* d = work[w];
        if ((d->op == Op::And || d->op == Op::Or) && n + 2 <= 4) {
            work[n++] = d->ops[0], work[n++] = d->ops[1];
        } else if (is_int_compare(d->op) && d->ops.size() == 2
                   && ((same_value(d->ops[0], x) && same_value(d->ops[1], y))
                       || (same_value(d->ops[0], y) && same_value(d->ops[1], x)))) {
            return true;
        }
    }
    return false;
}

inline Op mirrored_compare(Op op) {
    static constexpr Op mirror[] = {Op::Eq, Op::Ne, Op::Sgt, Op::Sge, Op::Slt, Op::Sle, Op::Ugt, Op::Uge, Op::Ult,
                                    Op::Ule};
    return mirror[int(op) - int(Op::Eq)];
}
inline Op inverted_compare(Op op) {
    static constexpr Op inverse[] = {Op::Ne, Op::Eq, Op::Sge, Op::Sgt, Op::Sle, Op::Slt, Op::Uge, Op::Ugt, Op::Ule,
                                     Op::Ult};
    return inverse[int(op) - int(Op::Eq)];
}
inline const Inst* compare_with_const(const Inst* c, const Inst* x, bool taken, Op& op) {
    if (!is_int_compare(c->op)) return nullptr;
    bool left = c->ops[0] == x && c->ops[1]->is_const();
    if (!left && !(c->ops[1] == x && c->ops[0]->is_const())) return nullptr;
    op = left ? c->op : mirrored_compare(c->op);
    if (!taken) op = inverted_compare(op);
    return c->ops[left ? 1 : 0];
}

inline bool eval_compare(Op op, i64 x, i64 y, bool wide) {
    u64 ux = wide ? u64(x) : u32(x), uy = wide ? u64(y) : u32(y);
    i64 sx = wide ? x : i32(x), sy = wide ? y : i32(y);
    switch (op) {
        case Op::Eq: return ux == uy;
        case Op::Ne: return ux != uy;
        case Op::Ult: return ux < uy;
        case Op::Ule: return ux <= uy;
        case Op::Ugt: return ux > uy;
        case Op::Uge: return ux >= uy;
        case Op::Slt: return sx < sy;
        case Op::Sle: return sx <= sy;
        case Op::Sgt: return sx > sy;
        default: return sx >= sy;
    }
}

inline i64 fold_int_unary(Op op, i64 x) {
    switch (op) {
        case Op::ZExt: return u32(x);
        case Op::SExt8: return i8(x);
        case Op::ZExt8: return u8(x);
        case Op::SExt16: return i16(x);
        case Op::ZExt16: return u16(x);
        case Op::Neg: return i64(0 - u64(x));
        case Op::Not: return ~x;
        default: return x;
    }
}

inline bool fold_int_binary(Op op, i64 x, i64 y, bool wide, i64& r) {
    u64 ux = wide ? u64(x) : u32(x), uy = wide ? u64(y) : u32(y);
    i64 sh = shift_count(y, wide ? 64 : 32);
    switch (op) {
        case Op::Add: r = i64(ux + uy); return true;
        case Op::Sub: r = i64(ux - uy); return true;
        case Op::Mul: r = i64(ux * uy); return true;
        case Op::MulHU:
            r = i64(u64((u128(ux) * uy) >> 64));
            return wide;
        case Op::MulHS:
            r = i64((static_cast<__int128>(x) * static_cast<__int128>(y)) >> 64);
            return wide;
        case Op::And: r = x & y; return true;
        case Op::Or: r = x | y; return true;
        case Op::Xor: r = x ^ y; return true;
        case Op::Shl: r = i64(ux << sh); return true;
        case Op::Shr: r = i64(ux >> sh); return true;
        case Op::Sar: r = x >> sh; return true;
        case Op::Rotl: r = sh ? i64(ux << sh | ux >> ((wide ? 64 : 32) - sh)) : x; return true;
        case Op::SDiv:
        case Op::SRem:
            if (y == 0 || y == -1) return false;
            r = op == Op::SDiv ? x / y : x % y;
            return true;
        case Op::UDiv:
        case Op::URem:
            if (uy == 0) return false;
            r = i64(op == Op::UDiv ? ux / uy : ux % uy);
            return true;
        default:
            if (!is_int_compare(op)) return false;
            r = eval_compare(op, x, y, wide);
            return true;
    }
}

inline bool ovf_of_consts(i64 kind, i64 x, i64 y, bool wide) {
    int op = int(kind & 3);
    auto ovf = [op](auto a, auto b, auto& r) {
        return op == ovf_add ? __builtin_add_overflow(a, b, &r)
            : op == ovf_sub    ? __builtin_sub_overflow(a, b, &r)
                              : __builtin_mul_overflow(a, b, &r);
    };
    if (kind & ovf_unsigned) {
        u64 r;
        u64 a = wide ? u64(x) : u32(x), b = wide ? u64(y) : u32(y);
        return ovf(a, b, r) || (!wide && r > 0xffffffffu);
    }
    if (!wide) x = i32(x), y = i32(y);
    i64 r;
    return ovf(x, y, r) || (!wide && (r < INT32_MIN || r > INT32_MAX));
}

inline bool compare_interval(Op op, i64 k, bool wide, u64& lo, u64& hi, bool& sgn) {
    u64 max = wide ? ~u64{0} : 0xffffffffu, v = u64(k) & max;
    sgn = op >= Op::Slt && op <= Op::Sge;
    if (sgn) v ^= wide ? u64{1} << 63 : u64{1} << 31;
    switch (op) {
        case Op::Eq: lo = hi = v; return true;
        case Op::Slt:
        case Op::Ult: lo = 0, hi = v - 1; return v != 0;
        case Op::Sle:
        case Op::Ule: lo = 0, hi = v; return true;
        case Op::Sgt:
        case Op::Ugt: lo = v + 1, hi = max; return v != max;
        case Op::Sge:
        case Op::Uge: lo = v, hi = max; return true;
        case Op::Ne:
            if (v == 0) return lo = 1, hi = max, true;
            if (v == max) return lo = 0, hi = max - 1, true;
            return false;
        default: return false;
    }
}

struct RangeMeet {
    u64 lo[2] = {0, 0}, hi[2] = {~u64{0}, ~u64{0}};
    bool any[2] = {false, false};
    void add(Op fop, i64 fk, bool fv, bool wide) {
        u64 flo, fhi;
        bool sgn;
        if (!compare_interval(fv ? fop : inverted_compare(fop), fk, wide, flo, fhi, sgn)) return;
        lo[sgn] = std::max(lo[sgn], flo), hi[sgn] = min(hi[sgn], fhi), any[sgn] = true;
    }
    int decide(Op op, i64 k, bool wide) const {
        u64 qlo, qhi;
        bool qsgn;
        if (!compare_interval(op == Op::Ne ? Op::Eq : op, k, wide, qlo, qhi, qsgn)) return -1;
        u64 l = 0, h = ~u64{0}, sb = wide ? u64{1} << 63 : u64{1} << 31;
        bool some = false;
        for (int o = 0; o < 2; ++o) {
            if (!any[o]) continue;
            u64 a = lo[o], b = hi[o];
            if (a > b) return -1;
            if (o != qsgn) {
                if ((a & sb) != (b & sb)) continue;
                a ^= sb, b ^= sb;
            }
            l = std::max(l, a), h = min(h, b), some = true;
        }
        if (!some || l > h) return -1;
        int r = l >= qlo && h <= qhi ? 1 : h < qlo || l > qhi ? 0 : -1;
        return r < 0 ? -1 : op == Op::Ne ? !r : r;
    }
};

inline int implied_by_range(Op fop, i64 fk, bool fv, Op op, i64 k, bool wide) {
    RangeMeet m;
    m.add(fop, fk, fv, wide);
    return m.decide(op, k, wide);
}

}

}  // extern "C++"
