// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.

export module ftlc.front:sema_deduce;

import std.compat;
import :parser_impl;

export extern "C++" {

namespace Ftl {

struct Deduction {
    Parser& ps;
    Vec<TArg> out;
    TBound bound;
    bool nondeduced = false;
    bool ordering = false;
    u64 given = 0;
    const ThinVec<i32>* value_type_of = nullptr;
    const ThinVec<bool>* value_packs = nullptr;
    usize conflict = SIZE_MAX;
    Type *conflict_a = nullptr, *conflict_b = nullptr;
    struct Cur {
        usize idx;
        Type* el;
    };
    Vec<Cur> cur;
    struct El {
        Type* t;
        const TArg* v = nullptr;
        Type* decl = nullptr;
        bool by_auto = false;
    };
    using Els = SmallVec<El, 8>;
    TemplateDef* decl_of = nullptr;

    Deduction(Parser& p, usize n) : ps(p) { out.assign(n, TArg{}), bound.assign(n, false); }
    Deduction(Parser& p, const Vec<TArg>& o, const TBound& b) : ps(p), out(o), bound(b) {}
    Deduction(Parser& p, Vec<TArg>&& o, TBound&& b) : ps(p), out(std::move(o)), bound(std::move(b)) {}

    void take(Deduction&& o) {
        out = std::move(o.out), bound = std::move(o.bound), nondeduced = o.nondeduced, cur = std::move(o.cur);
        conflict = o.conflict, conflict_a = o.conflict_a, conflict_b = o.conflict_b;
    }
    static bool participates(const Type* t, int depth = 0) {
        if (!t || depth > 32) return false;
        if (t->mem_of && (participates(t->mem_of, depth + 1) || participates(t->base, depth + 1))) return true;
        switch (t->kind) {
            case TypeKind::TParam: return t->count >= 0 || is_arg_pack(t);
            case TypeKind::Void: return (t->copy_in && t->vph == 1) || (t->tmpl && t->tmpl->ttp_index >= 0);
            case TypeKind::Struct: return (t->is_vector() || t->sd) && t->base && participates(t->base, depth + 1);
            case TypeKind::Ptr:
            case TypeKind::Ref: return participates(t->base, depth + 1);
            case TypeKind::Array: return is_value_param(t->count) || participates(t->base, depth + 1);
            case TypeKind::Func:
                if (is_value_param(t->count) || participates(t->base, depth + 1)) return true;
                return any_of(t->params, [&](const Type* q) { return participates(q, depth + 1); });
            case TypeKind::Dep:
                if (!t->tmpl) return t->count == Parser::pattern_pack_marker && !t->params.empty() && participates(t->params[0], depth + 1);
                if (t->tmpl->ttp_index >= 0) return true;
                return any_of(t->params, [&](const Type* q) { return participates(q, depth + 1); });
            default: return false;
        }
    }
    void grow(usize i) {
        if (i >= out.size()) out.resize(i + 1), bound.resize(i + 1, false);
    }
    static bool is_value(const Type* t) {
        return (t->kind == TypeKind::Void && t->copy_in) || (t->ntv && t->kind != TypeKind::TParam);
    }
    static Type* uq(Type* t) { return Types::unqual(t); }
    static u8 inner_cv(const Type* t) {
        u8 cv = t->cv;
        for (t = uq(const_cast<Type*>(t)); t->kind == TypeKind::Array; t = t->base) cv |= t->base->cv;
        return cv;
    }
    static Type* elems_cv(Type* t, u8 cv) {
        if (t->kind != TypeKind::Array) return Types::qual(uq(t), u8(t->cv | cv));
        return Types::array(elems_cv(t->base, cv), t->count);
    }
    static TArg elem_targ(const Type* t) {
        TArg a{nullptr, t->count, t->nt_obj()};
        if (t->tmpl) a.set_tt(t->tmpl);
        if (Func* f = t->nt_fn()) a.set_fn(f);
        a.vph = t->vph, a.vty = t->base, a.ref_param = t->nt_ref;
        return a;
    }
    static Type* expansion(Type* t) {
        if (!t) return nullptr;
        if (t->kind == TypeKind::Dep && !t->tmpl && t->count == Parser::pattern_pack_marker && !t->params.empty())
            return t->params[0];
        return Parser::find_pack(t) ? t : nullptr;
    }

    static bool same_params(const Type* x, const Type* y) {
        for (usize i = 0; i < x->params.size(); ++i)
            if (!same(x->params[i], y->params[i])) return false;
        return true;
    }
    static bool same(const Type* x, const Type* y) {
        if (!x || !y) return x == y;
        if (x->cv != y->cv) return false;
        x = uq(const_cast<Type*>(x)), y = uq(const_cast<Type*>(y));
        if (x == y) return true;
        if (is_value(x) || is_value(y))
            return is_value(x) && is_value(y) && x->count == y->count && x->vph == y->vph && x->nt_fn() == y->nt_fn()
                && x->nt_obj() == y->nt_obj();
        if (x->kind != y->kind || x->pcv != y->pcv || x->rref != y->rref || !x->mem_of != !y->mem_of || x->mref != y->mref)
            return false;
        if (x->mem_of && !same(x->mem_of, y->mem_of)) return false;
        if (x->mem_of && x->kind != TypeKind::Ptr) return same(x->base, y->base);
        switch (x->kind) {
            case TypeKind::TParam:
                if (is_arg_pack(x) || is_arg_pack(y))
                    return is_arg_pack(x) && is_arg_pack(y) && x->params.size() == y->params.size() && same_params(x, y);
                return x->count == y->count && x->pack == y->pack && x->ntv == y->ntv;
            case TypeKind::Void:
                if (x->tmpl || y->tmpl) return x->tmpl == y->tmpl;
                return true;
            case TypeKind::Dep:
                if (x->tmpl != y->tmpl || x->count != y->count || x->params.size() != y->params.size()) return false;
                if (!x->tmpl && x->count != Parser::pattern_pack_marker) return false;
                return same_params(x, y) && (x->base == y->base || same(x->base, y->base));
            case TypeKind::Ptr:
            case TypeKind::Ref: return x->nullp == y->nullp && same(x->base, y->base);
            case TypeKind::Array: return x->count == y->count && same(x->base, y->base);
            case TypeKind::Func:
                if (x->nx != y->nx || x->variadic != y->variadic || x->params.size() != y->params.size()
                    || x->fn_const != y->fn_const || x->fn_vol != y->fn_vol)
                    return false;
                return same_params(x, y) && same(x->base, y->base);
            default: break;
        }
        return Parser::same_type(const_cast<Type*>(x), const_cast<Type*>(y));
    }

    bool bind_type(usize i, Type* a) {
        grow(i);
        if (bound[i]) {
            Type* t = out[i].ty;
            if (t && same(t, a)) return true;
            conflict = i, conflict_a = t, conflict_b = a;
            return false;
        }
        out[i] = {a, 0};
        bound[i] = true;
        return true;
    }
    bool bind_value(usize i, TArg v) {
        grow(i);
        v.ty = nullptr;
        if (bound[i]) return !out[i].ty && !out[i].tt() && ps.same_value_targ(out[i], v);
        out[i] = v;
        bound[i] = true;
        return true;
    }
    bool bind_tt(const TemplateDef* pt, TemplateDef* to) {
        if (pt->ttp_index < 0) return pt == to;
        if (!pt->ttp_kinds_fit(to)) return false;
        usize i = usize(pt->ttp_index);
        grow(i);
        if (bound[i]) return out[i].tt() == to;
        out[i] = TArg{};
        out[i].set_tt(to);
        bound[i] = true;
        return true;
    }
    bool bind_pack(usize i, Type* pk) {
        grow(i);
        if (bound[i]) return out[i].ty && same(out[i].ty, pk);
        out[i] = {pk, 0};
        bound[i] = true;
        return true;
    }
    bool bind_elem(usize i, Type* a) {
        for (Cur& c : cur)
            if (c.idx == i) {
                if (c.el) return same(c.el, a);
                c.el = a;
                return true;
            }
        return is_arg_pack(a) && bind_pack(i, a);
    }
    bool in_cur(usize i) const {
        return any_of(cur, [&](const Cur& c) { return c.idx == i; });
    }

    bool decl_fits(usize i, const El& a) {
        if (!a.decl || !decl_of || given_bit(given, i) || i >= decl_of->params.size()) return true;
        Type* dt = ps.nttp_declared_int(decl_of, &decl_of->params[i]);
        return !dt || Parser::same_type(dt, uq(a.decl));
    }
    bool value(const Type* p, El a) {
        TArg v = a.v ? *a.v : elem_targ(a.t);
        if (p->vph == 2) return nondeduced = !(ordering && v.vph == 1);
        if (p->vph != 1)
            return ps.same_value_targ(elem_targ(p), v)
                && (!a.by_auto || !a.decl || Parser::same_type(p->base ? p->base : int_type, a.decl));
        if (!is_value_param(p->count)) return false;
        usize i = value_param_index(p->count);
        if (!decl_fits(i, a)) return false;
        if (in_cur(i)) return bind_elem(i, a.t);
        if (!bind_value(i, v)) return false;
        Type* vt = a.decl ? a.decl : value_arg_type(v);
        if (!vt || !value_type_of || i >= value_type_of->size()) return true;
        if ((*value_type_of)[i] < 0) {
            i32 at = -2 - (*value_type_of)[i];
            if (!decl_of || at < 0) return true;
            Type* dp = ps.value_type_pat(decl_of, usize(at));
            return !dp || type(dp, uq(vt));
        }
        i32 to = (*value_type_of)[i];
        vt = uq(vt);
        if (to >= value_ptr_to) {
            if (vt->kind != TypeKind::Ptr) return true;
            if (vt == nullptr_type) return false;
            u8 pcv = u8(to / value_ptr_to - 1);
            vt = pointee(vt), to %= value_ptr_to;
            if ((vt->cv & pcv) != pcv) return true;
            vt = Types::qual(uq(vt), u8(vt->cv & ~pcv));
        }
        usize t = usize(to);
        return (t < bound.size() && bound[t]) || bind_type(t, vt);
    }

    bool type(Type* p, Type* a) { return deduce(p, 0, a, 0); }

    static bool has_literal(const Type* p) {
        auto literal = [](const Type* q) { return q && is_value(q) && q->vph != 1 && q->vph != 2; };
        auto expands = [](Type* q) { return q && (expansion(q) || is_arg_pack(q)); };
        return any_of(p->params, literal) && none_of(p->params, expands);
    }
    bool literal_mismatch(Type* p, Type* a) {
        TemplateDef* tt;
        Els al;
        SmallVec<TArg, 4> own;
        if (!template_args(p, a, p->params.size(), &tt, al, own) || tt != p->tmpl) return false;
        for (usize i = 0; i < p->params.size() && i < al.size(); ++i) {
            Type* q = p->params[i];
            if (expansion(al[i].t)) return false;
            if (q && is_value(q) && q->vph != 1 && q->vph != 2
                && (!is_value(al[i].t) || !ps.same_value_targ(elem_targ(q), al[i].v ? *al[i].v : elem_targ(al[i].t))))
                return true;
        }
        return false;
    }

    bool deduce(Type* p, u8 pc, Type* a, u8 ac) {
        if (!p || !a) return p == a;
        if (p->kind == TypeKind::Void && p->tmpl)
            return a->kind == TypeKind::Void && a->tmpl && bind_tt(p->tmpl, a->tmpl);
        if (is_value(p)) return is_value(a) && value(p, {a});
        pc |= p->cv, ac |= a->cv;
        p = uq(p), a = uq(a);
        if (pc && p->kind == TypeKind::Array) p = elems_cv(p, pc), pc = 0;
        if (ac && a->kind == TypeKind::Array) a = elems_cv(a, ac), ac = 0;
        if (pc && !ac && a->kind == TypeKind::Array && p->kind == TypeKind::TParam)
            if (Type* m = Parser::array_minus_cv(a, pc)) a = m, pc = 0;
        if (p->kind == TypeKind::TParam) {
            if (p->count == Type::unknown_count)
                return is_arg_pack(a) && list(p->params, elems_of(a->params));
            if (p->count < 0) return pc == ac && same(p, a);
            if ((is_value(a) && !p->ntv) || (a->kind == TypeKind::Void && a->tmpl && !p->pack)) return false;
            if (usize i = usize(p->count); !p->pack && i < bound.size() && bound[i] && out[i].ty) {
                Type* h = out[i].ty;
                u8 hcv = u8(h->cv | pc);
                if ((!(h->cv & pc) || given_bit(given, i)) && same(hcv ? Types::qual(uq(h), hcv) : uq(h), ac ? Types::qual(a, ac) : a)) return true;
            }
            if (pc & ~ac) return false;
            Type* t = (ac & ~pc) ? Types::qual(a, u8(ac & ~pc)) : a;
            if (p->pack) return bind_elem(usize(p->count), t);
            return bind_type(usize(p->count), t);
        }
        if (pc != ac) return false;
        if (p->kind == TypeKind::Dep && !p->tmpl) {
            if (p->count == Parser::pattern_pack_marker) return false;
            return nondeduced = true;
        }
        if (p->mem_of && p->kind != TypeKind::Ptr
            && (Parser::is_dependent(p->mem_of) || (p->base && Parser::is_dependent(p->base)))) {
            Type* m = a->kind == TypeKind::Ptr ? ps.member_fn_type(a) : a->base;
            return a->mem_of && m && p->base && type(p->mem_of, a->mem_of) && type(p->base, m);
        }
        if (p->kind == TypeKind::Struct) {
            if (ps.is_function_wrapper(p) && p->base && Parser::is_dependent(p->base))
                return ps.is_function_wrapper(a)
                    && ps.move_only_wrappers_.contains(p->sd) == ps.move_only_wrappers_.contains(a->sd)
                    && type(p->base, a->base);
            if (p->is_vector()) return a->is_vector() && type(p->base, a->base);
            return Parser::same_type(p, a);
        }
        if (!Parser::is_dependent(p) && !participates(p)) return same(p, a);
        if (p->mem_of && p->kind == TypeKind::Ptr && p->mref != a->mref) return false;
        switch (p->kind) {
            case TypeKind::Ptr:
            case TypeKind::Ref:
                if (a->kind != p->kind || (p->kind == TypeKind::Ref && a->rref != p->rref) || a->nullp != p->nullp)
                    return false;
                if ((p->mem_of || a->mem_of) && p->pcv != a->pcv) return false;
                if (!p->mem_of != !a->mem_of) return false;
                if (p->mem_of && !type(p->mem_of, a->mem_of)) return false;
                return deduce(p->base, p->pcv, a->base, a->pcv);
            case TypeKind::Array:
                if (a->kind != TypeKind::Array) return false;
                if (is_value_param(p->count)) {
                    if (a->count < 0 && !is_value_param(a->count)) return false;
                    usize i = value_param_index(p->count);
                    if (in_cur(i)) return bind_elem(i, ps.ntv_type(a->count, nullptr)) && type(p->base, a->base);
                    bool typed = value_type_of && i < value_type_of->size() && (*value_type_of)[i] >= 0
                        && (*value_type_of)[i] < value_ptr_to;
                    TArg v{nullptr, a->count};
                    if (typed) v.vty = ulong_type;
                    if (!bind_value(i, v)) return false;
                    if (typed && !bind_type(usize((*value_type_of)[i]), ulong_type)) return false;
                } else if (p->count < Type::ctad_count) {
                    nondeduced = true;
                } else if (p->count != a->count) {
                    return false;
                }
                return type(p->base, a->base);
            case TypeKind::Func:
                if (a->kind != TypeKind::Func || p->fn_const != a->fn_const || p->fn_vol != a->fn_vol || p->mref != a->mref
                    || p->variadic != a->variadic || !type(p->base, a->base))
                    return false;
                if (is_value_param(p->count)) {
                    if (!bind_value(value_param_index(p->count), TArg{nullptr, a->nx})) return false;
                } else if (p->nx != a->nx) {
                    return false;
                }
                return list(p->params, elems_of(a->params), true);
            case TypeKind::Dep: return template_id(p, a);
            default: return same(p, a);
        }
    }

    static Els elems_of(ListRef<Type*> ts) {
        Els r;
        r.reserve(ts.size());
        for (Type* t : ts) r.push_back({t});
        return r;
    }

    bool template_args(Type* p, Type* a, usize n, TemplateDef** tt, Els& al, SmallVec<TArg, 4>& own) {
        *tt = nullptr;
        auto view = [&](TemplateDef* t, ListRef<Type*> as) {
            *tt = t;
            for (usize j = 0; j < as.size() && j < n; ++j) al.push_back({as[j]});
            return true;
        };
        if (p->tmpl->runtime) {
            static const u32 sv_sym = interner().intern("__ftl_ustring_view");
            bool sv = p->tmpl->name == sv_sym;
            if (sv || ps.is_hook(p->tmpl->name, HookId::lib_basic_string)) {
                if (!sv && a->is_struct() && a->sd->tmpl && a->sd->tmpl == ps.hook_template(HookId::lib_astring)) {
                    Vec<Type*> as;
                    for (auto& b : a->sd->bindings) as.push_back(b.second.ty);
                    return view(p->tmpl, as);
                }
                if (sv ? a->is_struct() && a->sd->str_view : a->is_string()) {
                    Vec<Type*> as = {char_type};
                    for (TemplateDef* part : {ps.hook_template(HookId::lib_char_traits), ps.named_template("allocator")})
                        as.push_back(part ? ps.instantiate_class(part, {{char_type, 0}}) : nullptr);
                    return view(p->tmpl, as);
                }
            }
        }
        if (p->tmpl->ttp_index >= 0 && a->is_string()) {
            Vec<Type*> as;
            TemplateDef* t = nullptr;
            return ps.builtin_ttp_view(a, &t, as) && view(t, as);
        }
        if (a->kind == TypeKind::Dep && a->tmpl) {
            if (a->count != p->count) return false;
            *tt = a->tmpl;
            bool ttps = p->tmpl->ttp_index >= 0 && a->tmpl->ttp_index >= 0 && !p->tmpl->ttp_pack;
            for (usize j = 0; j < a->params.size() && (!ttps || j < n); ++j) al.push_back({a->params[j]});
            return true;
        }
        if (a->kind != TypeKind::Struct || a->is_string() || !a->sd) return false;
        if (a->is_vector() && a->base) {
            if (Parser::is_dependent(a->base)) {
                static Type alloc_of_a = [] {
                    Type t{};
                    t.kind = TypeKind::Dep;
                    t.count = -8;
                    return t;
                }();
                return view(a->sd->tmpl, {a->base, &alloc_of_a});
            }
            ps.vector_bindings(a);
        }
        TemplateDef* t = a->sd->spec_of ? a->sd->spec_of : a->sd->tmpl;
        if (p->tmpl->ttp_index < 0 && t != p->tmpl && a->sd->tmpl != p->tmpl) return false;
        if (!t) return false;
        *tt = p->tmpl->ttp_index < 0 ? p->tmpl : t;
        auto& bs = a->sd->primary_args.empty() ? a->sd->bindings : a->sd->primary_args;
        own.reserve(bs.size());
        for (usize j = 0; j < bs.size(); ++j) {
            const TArg& b = bs[j].second;
            if (j >= n && !is_arg_pack(b.ty)) {
                nondeduced |= p->tmpl->ttp_index < 0;
                break;
            }
            const TParamDef* q = j < t->params.size() ? &t->params[j] : nullptr;
            bool autop = q && q->type_pos && ps.toks_[q->type_pos].kind == Tok::KwAuto;
            if (is_arg_pack(b.ty)) {
                Type* pd = q && !q->is_type && !q->is_template ? ps.nttp_declared_int(t, q) : nullptr;
                for (Type* e : b.ty->params) {
                    bool plain = e->ntv && !e->nt_obj() && !e->nt_fn() && !e->vph;
                    al.push_back({e, nullptr, !plain ? nullptr : pd ? pd : autop ? (e->base ? e->base : int_type) : nullptr,
                                  autop && p->tmpl->ttp_index < 0});
                }
            } else if (b.ty) {
                al.push_back({b.ty});
            } else {
                const TArg* v = &b;
                bool plain = !b.tt() && !b.vph && !b.obj() && !b.fn();
                if (autop && plain && !b.vty) {
                    own.push_back(b);
                    own.back().vty = int_type;
                    v = &own.back();
                }
                Type* decl = !plain ? nullptr : autop ? v->vty : q && !q->is_pack ? ps.nttp_declared_int(t, q) : nullptr;
                al.push_back({ps.pack_elem(b), b.tt() ? nullptr : v, decl, autop && p->tmpl->ttp_index < 0});
            }
        }
        return true;
    }

    Type* with_defaults(Type* t) {
        TemplateDef* td = t->tmpl;
        if (td->ttp_index >= 0 || t->params.size() >= td->params.size()) return t;
        Vec<TArg> args;
        for (Type* q : t->params) {
            if (!q || q->kind == TypeKind::Void || is_arg_pack(q)) return t;
            args.push_back({q});
        }
        for (usize i = args.size(); i < td->params.size(); ++i)
            if (!td->params[i].is_type || td->params[i].is_pack || !td->params[i].dflt_pos) return t;
        bool sv = exchange(ps.in_pattern_, true);
        args = ps.template_args(td, std::move(args));
        Type* r = ps.instantiate_class(td, std::move(args));
        ps.in_pattern_ = sv;
        return r && r->kind == TypeKind::Dep && r->tmpl == td && r->params.size() == td->params.size() ? r : t;
    }

    bool template_id(Type* p, Type* a) {
        if (usize i = usize(p->tmpl->ttp_index); p->tmpl->ttp_index >= 0 && i < out.size() && bound[i]
            && out[i].tt() && out[i].tt()->is_alias && !ps.alias_of_template(out[i].tt())
            && std::ranges::all_of(p->params, [](Type* q) { return q && q->kind != TypeKind::Void; })) {
            Vec<TArg> as;
            for (Type* q : p->params) as.push_back(TArg{q});
            bool sv = exchange(ps.in_pattern_, true);
            Type* sub = ps.instantiate_alias(out[i].tt(), std::move(as));
            ps.in_pattern_ = sv;
            return sub && sub != p && type(sub, a);
        }
        TemplateDef* tt;
        Els al;
        SmallVec<TArg, 4> own;
        bool expands = any_of(p->params, [&](Type* q) { return is_arg_pack(q) || (expansion(q) && !element(q)); });
        if (a->kind == TypeKind::Dep && a->tmpl == p->tmpl && a->params.size() != p->params.size() && !expands)
            if (Type *pf = with_defaults(p), *af = with_defaults(a); pf != p || af != a) return template_id(pf, af);
        if (a->kind == TypeKind::Dep && a->tmpl && p->tmpl->ttp_index >= 0 && a->params.size() < p->params.size()
            && !expands)
            if (Type* af = with_defaults(a); af != a) {
                Type* c = ps.dep_type();
                c->tmpl = af->tmpl;
                c->params.assign(af->params.begin(), af->params.begin() + p->params.size());
                return template_id(p, c);
            }
        if (!template_args(p, a, expands ? SIZE_MAX : p->params.size(), &tt, al, own)) return false;
        if (p->tmpl->ttp_index >= 0) {
            if (a->kind == TypeKind::Struct && !a->is_string()) {
                grow(usize(p->tmpl->ttp_index));
                if (!ps.bind_ttp(p, a, out, bound)) return false;
            } else if (!bind_tt(p->tmpl, tt)) {
                return false;
            }
        } else if (tt != p->tmpl) {
            return false;
        }
        return list(p->params, al);
    }

    bool element(Type* q) const {
        SmallVec<PackAt, 4> idx;
        if (Type* pat = expansion(q)) packs_in(pat, idx);
        return !idx.empty() && std::ranges::all_of(idx, [&](const PackAt& k) { return in_cur(k.first); });
    }
    bool list(ListRef<Type*> pl0, const Els& al, bool fn = false) {
        SmallVec<Type*, 8> pl;
        for (Type* q : pl0)
            if (is_arg_pack(q))
                for (Type* e : q->params) pl.push_back(e);
            else
                pl.push_back(q);
        usize j = 0;
        for (usize i = 0; i < pl.size(); ++i) {
            Type* q = pl[i];
            if (!q) {
                if (j < al.size()) ++j;
                continue;
            }
            Type* pat = expansion(q);
            bool elem = pat && element(q);
            if (elem) pat = nullptr;
            SmallVec<PackAt, 4> idx;
            if (pat) packs_in(pat, idx);
            if (pat) {
                if (i + 1 != pl.size()) return nondeduced = true;
                Vec<ThinVec<Type*>> got(idx.size());
                for (; j < al.size(); ++j) {
                    Type* ae = expansion(al[j].t);
                    usize n0 = cur.size();
                    for (auto& k : idx) cur.push_back({k.first, nullptr});
                    if (idx.size() == 1 && pat == idx[0].second && !decl_fits(idx[0].first, al[j])) return false;
                    bool ok = deduce(pat, 0, param(pat, ae ? ae : al[j].t, fn), 0);
                    for (usize k = 0; k < idx.size(); ++k)
                        if (Type* e = cur[n0 + k].el) got[k].push_back(e);
                    cur.resize(n0);
                    if (!ok) return false;
                }
                for (usize k = 0; k < idx.size(); ++k) {
                    Type* pk = ps.make_pack(std::move(got[k]));
                    pk->ntv = idx[k].second->ntv;
                    if (!bind_pack(idx[k].first, pk)) return false;
                }
                return true;
            }
            if (j >= al.size()) return false;
            if (!elem && expansion(al[j].t)) return false;
            if (is_value(q) ? !is_value(al[j].t) || !value(q, al[j]) : !deduce(q, 0, param(q, al[j].t, fn), 0))
                return false;
            ++j;
        }
        return j == al.size();
    }
    static Type* param(const Type* p, Type* a, bool fn) {
        return fn && a->kind == TypeKind::Ref && a->copy_in && !(p->kind == TypeKind::Ref && p->copy_in) ? a->base : a;
    }

    void packs_in(Type* t, SmallVec<PackAt, 4>& out) const {
        if (!t) return;
        if (t->kind == TypeKind::TParam && t->pack && t->count >= 0) {
            auto i = usize(t->count);
            if (none_of(out, [&](auto& k) { return k.first == i; })) out.push_back({i, t});
            return;
        }
        if (((is_value(t) && t->vph == 1) || t->kind == TypeKind::Array) && is_value_param(t->count)) {
            static Type value_pack = [] {
                Type v{};
                v.kind = TypeKind::TParam, v.pack = v.ntv = true;
                return v;
            }();
            usize i = value_param_index(t->count);
            if (value_packs && i < value_packs->size() && (*value_packs)[i] && none_of(out, [&](auto& k) { return k.first == i; }))
                out.push_back({i, &value_pack});
            if (t->kind != TypeKind::Array) return;
        }
        if (t->unq && t->unq != t) return packs_in(t->unq, out);
        if (t->kind == TypeKind::Func || t->kind == TypeKind::Dep)
            for (Type* p : t->params) packs_in(p, out);
        if (t->mem_of) packs_in(t->mem_of, out);
        if (t->kind != TypeKind::Struct || t->is_vector()) packs_in(t->base, out);
    }
};

}

}  // extern "C++"
