// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.

module ftlc.front;

import std.compat;

extern "C++" {

namespace Ftl {


bool Parser::deduce_funcaddr(TemplateDef* td, Type* fty, Vec<TArg>& out) {
    Deduction d(*this, td->params.size());
    if (!softly([&] { return d.type(td->pattern, fty); }) || contains(d.bound, false)) return false;
    out = std::move(d.out);
    return true;
}

bool Parser::deduce_conv(TemplateDef* td, Type* to, Vec<TArg>& out, TBound& bound) {
    Deduction d(*this, td->params.size());
    Type *p = td->pattern->base, *a = to;
    bool p_ref = p->kind == TypeKind::Ref;
    if (p_ref) p = pointee(p);
    if (a->kind == TypeKind::Ref) {
        a = pointee(a);
        if (!p_ref) a = Types::unqual(a);
    } else {
        p = p->kind == TypeKind::Array ? ptr(p->base) : p->kind == TypeKind::Func ? ptr(p) : Types::unqual(p);
        a = Types::unqual(a);
    }
    if (is_dependent(p) && !softly([&] { return d.type(p, a); })) return false;
    out = std::move(d.out), bound = std::move(d.bound);
    return true;
}

bool Parser::deduce_instance_args(TemplateDef* td, Type* fty, Vec<TArg>& out) {
    Deduction d(*this, td->params.size());
    const auto& pp = td->pattern->params;
    const auto& fp = fty->params;
    for (usize i = 0; i < pp.size(); ++i) {
        Type *pt = pp[i], *at = fp[fp.size() - pp.size() + i];
        if (pt->kind == TypeKind::Ref && at->kind == TypeKind::Ref) pt = pointee(pt), at = pointee(at);
        else if (pt->kind == TypeKind::Ref) pt = pointee(pt);
        else if (at->kind == TypeKind::Ref && at->copy_in) at = at->base;
        if (!d.type(pt, at)) return false;
    }
    if (contains(d.bound, false)) return false;
    out = std::move(d.out);
    return true;
}

void Parser::deduce_tables(TemplateDef* td) {
    if (td->deduce_tables) return;
    td->deduce_tables = true;
    if (none_of(td->params, [](const TParamDef& q) { return !q.is_type && !q.is_template; })) return;
    for (const TParamDef& q : td->params) {
        i32 t = -1;
        if (!q.is_type && !q.is_template && q.type_pos) {
            usize pos = q.type_pos;
            u8 cv = 0;
            auto skip_cv = [&] {
                for (Tok k; (k = toks_[pos].kind) == Tok::KwConst || k == Tok::KwVolatile; ++pos)
                    cv |= k == Tok::KwConst ? Type::cv_const : Type::cv_volatile;
            };
            skip_cv();
            usize name_at = pos++;
            skip_cv();
            bool ptr = toks_[pos].kind == Tok::Star;
            u8 pcv = cv;
            if (ptr) ++pos, skip_cv();
            Tok next = toks_[pos].kind;
            if (toks_[name_at].kind == Tok::Ident
                && ((next == Tok::Ident && toks_[pos + 1].kind != Tok::ColonColon) || next == Tok::Ellipsis
                    || next == Tok::Comma || next == Tok::Gt || next == Tok::Assign))
                for (usize j = 0; j < td->params.size(); ++j)
                    if (td->params[j].is_type && !td->params[j].is_pack && td->params[j].sym == toks_[name_at].sym)
                        t = i32(j) + (ptr ? value_ptr_to * (1 + pcv) : 0);
            if (t < 0 && type_names_tparam(td, q.type_pos)) t = -2 - i32(q.type_pos);
        }
        td->value_type_of.push_back(t);
        td->value_packs.push_back(q.is_pack && !q.is_type && !q.is_template);
    }
}

bool Parser::type_names_tparam(const TemplateDef* td, usize pos) const {
    for (usize k = pos, d = 0;; ++k) {
        Tok x = toks_[k].kind;
        if ((d == 0 && (x == Tok::Comma || x == Tok::Gt || x == Tok::Shr || x == Tok::Assign || x == Tok::Ellipsis))
            || x == Tok::Eof || x == Tok::Semi || x == Tok::LBrace)
            return false;
        i64 n = (x == Tok::LParen) - (x == Tok::RParen) + angle_nesting(x);
        d = usize(max<i64>(0, i64(d) + n));
        if (x == Tok::Ident && any_of(td->params, [&](const TParamDef& p) {
                return p.is_type && !p.is_pack && p.sym == toks_[k].sym;
            }))
            return true;
    }
}

Type* Parser::value_type_pat(TemplateDef* td, usize at) {
    for (auto& [k, p] : value_type_pats_[td])
        if (k == at) return p;
    Type* p = value_type_pattern(td, at);
    if (p && !p->mem_of && p->kind != TypeKind::Ptr && p->kind != TypeKind::Ref && p->kind != TypeKind::Func
        && p->kind != TypeKind::Array)
        p = nullptr;
    value_type_pats_[td].push_back({at, p});
    return p;
}

Type* Parser::value_type_pattern(TemplateDef* td, usize pos) {
    SavedState s = save();
    push_floor_scope();
    fn_ = nullptr;
    cur_ns_ = td->ns;
    cur_class_ = td->owner, body_class_ = nullptr;
    if (td->owner) enter_class_scope(td->owner), push_scope();
    bind_placeholders(td);
    pos_ = pos;
    Type* t = nullptr;
    bool sv_pat = exchange(in_pattern_, true);
    if (!softly([&] {
        DeclSpec ds = decl_spec();
        u32 name = 0;
        return (t = declarator(ds, &name, nullptr)) != nullptr;
    }, true)) t = nullptr;
    in_pattern_ = sv_pat;
    if (td->owner) pop_scope();
    pop_scope();
    restore(s);
    return t;
}

bool Parser::deduces_from(Type* p, Type* a) {
    Deduction d(*this, 0);
    return d.type(p, a);
}

bool Parser::alias_constraints_hold(TemplateDef* alias, Type* p, Type* a) {
    Deduction d(*this, alias->params.size());
    return d.type(p, a) && check_constraints(alias, d.out);
}

Type* Parser::ctad_inherited(TemplateDef* td, Vec<Expr*>& args, bool copy_init, Vec<ConvSeq>& ranks, int depth0) {
    if (auto it = no_inherit_.find(td); depth0 > 8 || (it != no_inherit_.end() && it->second == td->pos)) return nullptr;
    usize k = td->pos;
    while (toks_[k].kind != Tok::LBrace && toks_[k].kind != Tok::Semi && toks_[k].kind != Tok::Eof) ++k;
    if (toks_[k].kind != Tok::LBrace || td->params.empty() || td->params.back().is_pack) return nullptr;
    bool any = false;
    usize i = k + 1;
    for (usize depth = 1; depth && toks_[i].kind != Tok::Eof; ++i) {
        depth += toks_[i].kind == Tok::LBrace ? 1 : toks_[i].kind == Tok::RBrace ? -1 : 0;
        if (depth != 1 || toks_[i].kind != Tok::KwUsing || toks_[i + 1].kind != Tok::Ident) continue;
        any = true;
        usize n = i + 1;
        while (toks_[n + 1].kind == Tok::ColonColon && toks_[n + 2].kind == Tok::Ident) n += 2;
        const Entry* e = n == i + 1 ? lookup(toks_[n].sym)
                                    : lookup_in(toks_[n - 2].sym == S_std ? 0 : qualifier_ns(n, td->ns), toks_[n].sym);
        TemplateDef* bt = e && e->kind == EntryKind::Template ? static_cast<TemplateDef*>(e->p) : nullptr;
        if (!bt || !bt->is_class || toks_[n + 1].kind != Tok::Lt) continue;
        usize c = angle_end(n + 1);
        if (!c || toks_[c].kind != Tok::ColonColon || toks_[c + 1].kind != Tok::Ident || toks_[c + 1].sym != bt->name
            || toks_[c + 2].kind != Tok::Semi)
            continue;
        Vec<TArg> guided;
        TemplateDef* g = nullptr;
        Type* base = nullptr;
        if (softly([&] { return ctad_from_ctors(bt, args, guided, copy_init, &g); }) && ctad_ranks(g->pattern, args, ranks))
            base = instantiate_class(bt, guided);
        Vec<ConvSeq> r2;
        if (Type* b2 = ctad_inherited(bt, args, copy_init, r2, depth0 + 1); b2 && (!base || ctad_better(r2, ranks) > 0))
            base = b2, ranks = std::move(r2);
        if (!base) continue;
        Type* pat = nullptr;
        softly([&] {
            SavedState st = enter_template(td->ns);
            if (td->owner) enter_class_scope(td->owner), push_scope();
            ThinVec<PlainPair<u32, TArg>> b;
            for (usize j = 0; j < td->params.size(); ++j) {
                Type* ph = tparam_type(j);
                TArg a = td->params[j].is_type ? TArg{ph, 0} : TArg{nullptr, value_param(j)};
                a.vph = !td->params[j].is_type;
                b.push_back({td->params[j].sym, a});
            }
            bind_template_params(b);
            pos_ = n + 1;
            pat = instantiate_class(bt, parse_template_arg_list(bt));
            if (td->owner) pop_scope();
            pop_scope();
            restore(st);
            return pat != nullptr;
        });
        Deduction d(*this, td->params.size());
        if (!pat || !d.type(pat, base)) continue;
        for (usize j = 0; j < td->params.size(); ++j)
            if (!d.bound[j] && !td->params[j].dflt_pos) return nullptr;
        Vec<TArg> out;
        for (usize j = 0; j < td->params.size() && d.bound[j]; ++j) out.push_back(d.out[j]);
        return instantiate_class(td, out);
    }
    if (!any && !(pos_ >= k && pos_ <= i)) no_inherit_[td] = td->pos;
    return nullptr;
}

bool tparams_given(const Type* t, u64 n) {
    if (!t) return true;
    if (t->vph == 1 && is_value_param(t->count)) return given_bit(n, value_param_index(t->count));
    switch (t->vkind()) {
        case TypeKind::TParam: return !t->pack && t->count >= 0 && given_bit(n, usize(t->count));
        case TypeKind::Dep:
            for (const Type* p : t->params)
                if (!p || p->count == Type::ctad_count || !tparams_given(p, n)) return false;
            return t->count != Type::ctad_count;
        case TypeKind::Array:
            return (!is_value_param(t->count) || given_bit(n, value_param_index(t->count))) && tparams_given(t->base, n);
        case TypeKind::Ptr:
        case TypeKind::Ref: return tparams_given(t->base, n) && (!t->mem_of || tparams_given(t->mem_of, n));
        case TypeKind::Func:
            for (const Type* p : t->params)
                if (!tparams_given(p, n)) return false;
            return tparams_given(t->base, n);
        default: return !t->mem_of || (tparams_given(t->mem_of, n) && tparams_given(t->base, n));
    }
}

[[gnu::noinline]] static bool literal_mismatch(Parser& ps, Type* p, Type* a) { return Deduction(ps, 0).literal_mismatch(p, a); }

bool Parser::class_arg_mismatch(TemplateDef* td, const Vec<Expr*>& args) {
    static const u32 sym_ustring_view = interner().intern("__ftl_ustring_view");
    Type* pat = td->pattern;
    if (!pat || pat->kind != TypeKind::Func || td->is_class) return false;
    if (td->shape_of != pat) {
        td->shape_of = pat;
        td->param_ids.clear();
        bool any = false;
        for (Type* pp : pat->params) {
            if (find_pack(pp)) break;
            if (pp->kind == TypeKind::Ref && pp->copy_in) pp = pp->base;
            Type* bp = Types::unqual(unref(pp));
            bool x = !pp->mem_of && !bp->mem_of && bp->kind == TypeKind::Dep && bp->tmpl && bp->tmpl->ttp_index < 0
                && !bp->tmpl->is_alias && Deduction::participates(pp) && !tparams_given(pp, 0);
            td->param_ids.push_back(x ? bp : nullptr);
            any |= x;
        }
        if (!any) td->param_ids.clear();
    }
    for (usize i = 0; i < args.size() && i < td->param_ids.size(); ++i) {
        const Expr* a = args[i];
        if (a->kind == ExprKind::InitList || a->kind == ExprKind::FuncRef || !a->ty) return false;
        Type* at = Types::unqual(unref(a->ty));
        Type* p = td->param_ids[i];
        if (p && at->kind >= TypeKind::Bool && at->kind <= TypeKind::Double && !at->mem_of) return true;
        if (at->kind != TypeKind::Struct || !at->sd) continue;
        if (at->sd->lazy) return false;
        if (p && p->tmpl->runtime) {
            if (p->tmpl->name != sym_ustring_view && !is_hook(p->tmpl->name, HookId::lib_basic_string)
                && !instance_in_hierarchy(at, p->tmpl))
                return true;
        } else if (p) {
            int known = instance_in_hierarchy(at, p->tmpl);
            if (known < 0) return false;
            if (!known) return true;
            auto other = [&](const BaseSpec& b) { return b.ty && !instance_in_hierarchy(b.ty, p->tmpl); };
            if (Deduction::has_literal(p) && std::ranges::all_of(at->sd->bases, other)) {
                const auto& bs = at->sd->primary_args.empty() ? at->sd->bindings : at->sd->primary_args;
                for (usize j = 0; j < bs.size() && j < p->params.size(); ++j) {
                    const TArg& arg = bs[j].second;
                    if (is_arg_pack(arg.ty) || Deduction::expansion(arg.ty)) break;
                    const Type* q = p->params[j];
                    if (!arg.ty && !arg.tt() && q && Deduction::is_value(q) && q->vph != 1 && q->vph != 2
                        && q->count != arg.value)
                        return true;
                }
                auto [it, fresh] = literal_mismatch_memo_.try_emplace({p, at}, false);
                if (fresh || verify_memos()) {
                    bool m = literal_mismatch(*this, p, at);
                    if (!fresh && m != it->second) [[unlikely]] fatal(a->loc, "internal: stale literal mismatch memo");
                    it->second = m;
                }
                if (it->second) return true;
            }
        }
    }
    return false;
}

int Parser::instance_in_hierarchy(Type* t, TemplateDef* x) {
    if (!t->is_struct() || !t->sd || t->sd->lazy || t->is_string() || t->is_vector() || t->sd->lib_base) return -1;
    int r = (t->sd->spec_of ? t->sd->spec_of : t->sd->tmpl) == x || t->sd->tmpl == x;
    for (const BaseSpec& b : t->sd->bases) {
        int rb = b.ty ? instance_in_hierarchy(b.ty, x) : -1;
        if (rb < 0) return -1;
        r |= rb;
    }
    return r;
}

Type* Parser::ctad_deduce_alias(Type* ph, Vec<Expr*>& args, SrcLoc loc, bool paren, bool copy_init) {
    CtadFixed fixed;
    Vec<TArg> at;
    for (usize i = 0; i < ph->base->params.size(); ++i)
        if (Type* p = ph->base->params[i]; p->kind == TypeKind::TParam && !p->pack && !p->cv && p->count >= 0) {
            if (at.size() <= usize(p->count)) at.resize(usize(p->count) + 1);
            if (!at[p->count].ty) at[p->count].ty = tparam_type(i);
        }
    bool pack = any_of(ph->tmpl->params, [](const TParamDef& q) { return q.is_pack; });
    for (usize i = 0; !pack && i < ph->base->params.size() && i < ph->tmpl->params.size(); ++i) {
        Type* p = ph->base->params[i];
        if (p->kind == TypeKind::Void ? !p->vph && !ph->tmpl->params[i].is_type : !is_dependent(p))
            fixed.push_back({i, p->kind == TypeKind::Void ? Deduction::elem_targ(p) : TArg{p, 0}});
        else if (p->kind != TypeKind::Void && p->kind != TypeKind::TParam && (p = ctad_subst(p, at)))
            fixed.push_back({i, TArg{p, 0}});
    }
    Type* r = ctad_deduce_class(ph, args, loc, paren, copy_init, fixed.empty() ? nullptr : &fixed);
    if (fixed.empty() || !ph->tmpl->runtime || !r->is_struct() || !r->sd || r->sd->tmpl != ph->tmpl || deduces_from(ph->base, r))
        return r;
    Vec<TArg> xs;
    for (usize i = 0; i < r->sd->bindings.size() && i < ph->tmpl->params.size(); ++i) xs.push_back(r->sd->bindings[i].second);
    for (auto [i, a] : fixed) {
        if (i > xs.size() || (a.ty && !(a.ty = ctad_subst(a.ty, xs)))) return r;
        xs.resize(max(xs.size(), i + 1)), xs[i] = a;
    }
    return instantiate_class(ph->tmpl, xs);
}

Type* Parser::ctad_subst(Type* t, const Vec<TArg>& a) {
    if (t->kind == TypeKind::TParam && !t->pack && t->count >= 0) {
        Type* r = usize(t->count) < a.size() ? a[t->count].ty : nullptr;
        return r && t->cv ? Types::qual(r, u8(r->cv | t->cv)) : r;
    }
    if (t->kind == TypeKind::Ptr && !t->mem_of) {
        Type* e = ctad_subst(t->base, a);
        return e ? Types::qual(ptr(t->pcv ? Types::qual(e, u8(e->cv | t->pcv)) : e), t->cv) : nullptr;
    }
    if (t->is_vector() && t->sd->tmpl) {
        Type* e = ctad_subst(t->base, a);
        return e ? instantiate_class(t->sd->tmpl, {{e, 0}}) : nullptr;
    }
    if (t->kind != TypeKind::Dep || !t->tmpl || t->dep() || !t->tmpl->is_class) return is_dependent(t) ? nullptr : t;
    Type* c = arena().make<Type>(*t);
    c->ptr_cache = c->unq = c->quals = nullptr;
    Vec<TArg> xs;
    bool dep = false;
    for (Type*& p : c->params) {
        if (p->kind == TypeKind::Void ? p->vph != 0 : !(p = ctad_subst(p, a))) return nullptr;
        xs.push_back(p->kind == TypeKind::Void ? Deduction::elem_targ(p) : TArg{p, 0});
        dep |= is_dependent(p);
    }
    return dep ? c : instantiate_class(t->tmpl, xs);
}

}

}  // extern "C++"
