// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

// The module declarations the parser reads: `module`, `import` and `export`.
module ftlc.front;

import std.compat;
import ftlc.sys;
import ftlc.cppiso.modules;

extern "C++" {

namespace Ftl {

// Whether `::sym` is not declared where the parser is: the unit says `import std;` and nothing brings the C name in.
// A program that imports std.compat anywhere keeps them, since a module may pass it on. Unqualified C names are still
// found, which is more than the standard requires of an implementation.
bool Parser::global_c_names_hidden(u32 sym) const {
    if (in_runtime() || !macros_hidden()) return false;
    if (using_std_ || global_declared_.contains(sym) || global_lib_usings_.contains(sym)) return false;
    if (contains(*unit_hides_, sees_no_macros)) return false;
    auto it = std::upper_bound(unit_starts_.begin(), unit_starts_.end(), pos_);
    return (*unit_hides_)[usize(it - unit_starts_.begin()) - 1] == sees_no_global_names;
}

// Remembers a function or variable that a header declares in a global module fragment, as this unit's alone.
void Parser::note_fragment_decl(const void* p, SrcLoc loc) {
    if (!module_state_.name.empty() || module_state_.fragment <= unit_begin() || !p || bringing_) return;
    if (in_runtime() || depth() != 0 || class_body_depth_) return;
    if (!loc.line) loc = peek().loc();
    if (in_tu_main(loc)) return;
    if (unit_starts_.empty()) record_unit_starts();
    if (fragment_only_.try_emplace(p, FragmentDecl{loc.line, {{unit_begin()}}}).second) fragment_new_.push_back(p);
}

// Whether p is declared only by a header in another unit's global module fragment. A unit that includes that header
// itself sees it: the units of a program share one reading of a header, so what it declares is not declared again.
bool Parser::hidden_fragment(const void* p) const {
    auto it = fragment_only_.find(p);
    if (it == fragment_only_.end() || any_of(it->second.owners, [&](const OwnerSpan& s) { return s.holds(pos_); }))
        return false;
    if (!parse_setup.exact_reads || !parse_setup.line_reads) return true;
    usize unit = usize(std::upper_bound(unit_starts_.begin(), unit_starts_.end(), pos_) - unit_starts_.begin()) - 1;
    u32 read = read_of_line(it->second.line);
    return !read || unit >= parse_setup.exact_reads->size() || !reads_have((*parse_setup.exact_reads)[unit], read);
}

// A module or import declaration, or `export`. Without -fmodules only `import std;` is taken.
// With it, FTLC parses a program's units together, in the order their imports need. Each unit's own names are removed
// at its end, and an import replays what the interface exports.
bool Parser::module_decl() {
    bool exp = is_ident(sym_export_);
    usize at = exp ? 1 : 0;
    bool mod = is_ident(sym_module_, at), imp = is_ident(sym_import_kw_, at);
    if (!exp && !mod && !imp) return false;
    if (!exp && lookup(peek().sym)) return false;
    Tok k = peek(at + 1).kind;
    if (imp && k == Tok::Ident && peek(at + 1).sym == S_std) {
        usize n = at + (peek(at + 2).kind == Tok::Dot && is_ident(sym_compat_, at + 3) ? 4 : 2);
        if (peek(n).kind == Tok::Semi) {
            usize start = pos_;
            SrcLoc loc = peek().loc();
            if (exp) check_export(loc);
            pos_ += n + 1;
            check_import_place(start, loc);
            return true;
        }
    }
    bool name_next = k == Tok::Ident || k == Tok::Colon;
    if (!exp && (imp ? !name_next && k != Tok::Lt && k != Tok::StrLit : !name_next && k != Tok::Semi)) return false;
    const bool header_unit = imp && (k == Tok::Lt || k == Tok::StrLit);
    if (!lex_options.modules || header_unit)
        fatal_unsupported(peek().loc(), header_unit ? Unsupported::header_units : Unsupported::modules);
    SrcLoc loc = peek().loc();
    usize start = pos_;
    if (exp && !mod) check_export(loc);
    if (!mod && !imp) {
        next();
        Override exported(module_state_.exporting, true);
        if (!accept(Tok::LBrace)) {
            Override unbraced(module_state_.unbraced_export, i64(cur_ns_));
            top_level();
            return true;
        }
        while (!accept(Tok::RBrace)) {
            if (is(Tok::Eof)) fatal(loc, "unterminated export block");
            top_level();
        }
        return true;
    }
    if (cur_ns_) fatal(loc, "{} can only appear at global scope", mod ? "a module declaration" : "an import");
    pos_ += at + 1;
    if (mod && is(Tok::Semi)) {  // the global module fragment
        check_first_declaration(start, loc);
        module_state_.fragment = ++pos_;
        return true;
    }
    if (mod && is(Tok::Colon) && is_ident(S_private, 1)) {
        private_fragments_.push_back({{unit_begin()}, pos_});
        prog_.private_fragment = toks_[pos_ - 1].loc();
        pos_ += 2;
        expect(Tok::Semi);
        return true;
    }
    String name;
    while (is(Tok::Ident) || is(Tok::Dot) || is(Tok::Colon)) {
        Tok part = peek().kind;
        u32 sym = next().sym;
        if (mod && part == Tok::Ident && (sym == sym_module_ || sym == sym_import_kw_))
            fatal(loc, "'{}' cannot be part of a module name", interner().name(sym));
        if (part == Tok::Ident) name += interner().name(sym);
        else name += part == Tok::Dot ? '.' : ':';
    }
    expect(Tok::Semi);
    if (mod) {
        if (!module_state_.name.empty()) fatal(loc, "a translation unit has one module declaration");
        if (module_state_.fragment <= unit_begin()) check_first_declaration(start, loc);
        declare_module(name, exp, loc);
    } else {
        check_import_place(start, loc);
        if (usize colon = name.find(':'); colon != String::npos) {
            if (colon) fatal(loc, "a partition is imported as '{}', in its own module only", name.substr(colon));
            if (module_state_.name.empty()) fatal(loc, "a partition can only be imported in a unit of its module");
            name = module_state_.name + name;
        }
        if (!module_state_.name.empty() && name == module_state_.declared)
            fatal(loc, "module unit '{}' cannot import itself", name);
        if (exp && module_state_.internal_partitions.contains(name))
            fatal(loc, "'{}' is an implementation partition: it cannot be exported", name);
        if (!module_state_.importable.contains(name))
            unknown_module(name, loc, "is not declared by any unit before this one: add its interface unit");
        if (ModuleNames* record = module_record()) record->imports.push_back({name, exp});
        import_module(name);
    }
    return true;
}

void Parser::declare_module(const String& name, bool exported, SrcLoc loc) {
    module_state_.declared = name, module_state_.interface_unit = exported, module_state_.preamble = pos_;
    module_state_.name = name.substr(0, name.find(':'));
    if (!exported && name.find(':') != String::npos) module_state_.internal_partitions.insert(name);
    if (exported || name.find(':') != String::npos) {
        if (!module_state_.importable.insert(name).second) fatal(loc, "module '{}' is declared by two units", name);
        module_state_.exports = true, module_state_.pos = pos_, module_state_.unit = name;
    } else if (!module_state_.importable.contains(name))
        unknown_module(name, loc, "has no interface unit before this one");
    else import_module(name);  // an implementation unit imports its primary interface
}

// [module.import]: importing a unit imports what it exports by `export import`, and within its module all it imports.
// The records that reaches from `name`, within the module `within`, and whether each is of that module; with
// `from_inside`, `name` is the unit that looks, so all it imports counts.
Vec<Pair<const Parser::ModuleNames*, bool>> Parser::module_closure(const String& name, StringView within,
                                                                  bool from_inside, UnorderedSet<String>& seen) {
    Vec<Pair<const ModuleNames*, bool>> reached;
    Vec<String> todo{name};
    while (!todo.empty()) {
        String unit = std::move(todo.back());
        todo.pop_back();
        if (!seen.insert(unit).second) continue;
        auto found = module_names_.find(unit);
        if (found == module_names_.end()) continue;
        const bool same = StringView(unit).substr(0, unit.find(':')) == within;
        for (const auto& [imported, exported] : found->second.imports)
            if (same || exported || (from_inside && unit == name)) todo.push_back(imported);
        reached.push_back({&found->second, same});
    }
    return reached;
}

void Parser::import_module(const String& name) {
    for (auto [m, same] : module_closure(name, module_state_.name, false, imported_modules_)) {
        for (const ModuleName& n : m->names)
            if (same || n.exported) import_name(n);
        for (const ModuleTag& t : m->tags)
            if ((same || t.exported) && tags_.try_emplace(t.key, t.type).second)
                imported_.insert(t.type), tu_tags_.push_back({t.key, t.type});
        for (const ModuleUsing& u : m->usings)
            if (same || u.exported) import_using(u);
    }
    note_lookup_change();
}

// The directive takes effect where the import is, and goes with the importing unit.
void Parser::import_using(const ModuleUsing& u) {
    if (!u.target) {
        if (!u.ns) using_std_ = true, using_std_at_.push_back(pos_);
        else if (!nss_[u.ns].using_std_pos) nss_[u.ns].using_std_pos = pos_;
    } else {
        nss_[u.ns].usings.push_back(u.target);
        nss_[u.ns].using_pos.push_back(pos_);
    }
    user_using_pos_.insert(std::upper_bound(user_using_pos_.begin(), user_using_pos_.end(), pos_), pos_);
    forget_all_lookups();
}

// The directives of a view are in place while its code is read, at a position that every token follows.
void Parser::direct_view(View& v, bool on) {
    for (ModuleUsing& u : v.usings) {
        if (!u.target && !u.ns) continue;
        NsInfo& n = nss_[u.ns];
        if (!u.target) {
            std::swap(n.using_std_pos, v.std_pos);
        } else if (on) {
            n.usings.push_back(u.target), n.using_pos.push_back(0);
        } else {
            for (usize i = n.usings.size(); i--;)
                if (n.usings[i] == u.target && !n.using_pos[i]) {
                    n.usings.erase(n.usings.begin() + i), n.using_pos.erase(n.using_pos.begin() + i);
                    break;
                }
        }
    }
    if (any_of(v.usings, [](const ModuleUsing& u) { return !u.target && !u.ns; })) std::swap(using_std_, v.std_directive);
    if (!v.usings.empty()) forget_all_lookups();
}

void Parser::enter_view(usize at) {
    const ModuleSpan* span = nullptr;  // none for the current unit
    if (at < tu_start_) {
        auto after = std::upper_bound(module_spans_.begin(), module_spans_.end(), at,
                                      [](usize k, const ModuleSpan& s) { return k < s.begin; });
        if (after == module_spans_.begin() || at >= (after - 1)->end) return;  // no module unit: the view stays
        span = &*(after - 1);
    }
    if ((span ? span->unit : String()) == context_unit_) return;
    View& v = *views_.emplace_back(std::make_unique<View>());
    v.scopes = scopes_.size();
    if (module_view_) flip_view(*module_view_, false);
    v.below = std::exchange(module_view_, nullptr);
    v.outer = std::exchange(context_unit_, span ? span->unit : String());
    note_lookup_change();
    if (!span) return;

    UnitView& view = view_of(span->unit);
    for (u32 sym : view.differ) {
        auto& st = table_[sym];
        v.saved.push_back({sym, st});
        erase_if(st, [&](const Entry& e) { return e.depth == 0 && here_.contains(e.p); });
        for (const ModuleName* n : view.names.find(sym)->second) {
            if (!declares_function(n->entry)) {
                push_name(st, n->entry);
                continue;
            }
            Func* f = static_cast<Func*>(n->entry.p);
            auto overloads = std::ranges::find_if(st, [&](const Entry& e) {
                return e.depth == 0 && e.ns == f->ns && e.kind == EntryKind::Func;
            });
            if (overloads == st.end()) {
                st.push_back(n->entry);
                st.back().ns = f->ns;
                continue;
            }
            Func* last = static_cast<Func*>(overloads->p);
            while (last != f && last->next_overload) last = last->next_overload;
            if (last == f) continue;
            v.links.push_back({last, std::exchange(last->next_overload, f)});
            v.links.push_back({f, std::exchange(f->next_overload, nullptr)});
        }
    }
    v.usings = view.usings;
    v.std_directive = true;
    direct_view(v, true);
    module_view_ = &v;
    note_lookup_change();
}

// Only where the two views differ is anything exchanged, so what is shared costs nothing each time.
Parser::UnitView& Parser::view_of(const String& unit) {
    for (; here_locals_ < tu_local_.size(); ++here_locals_) here_.insert(tu_local_[here_locals_].second);
    for (; here_funcs_ < tu_main_funcs_.size(); ++here_funcs_) here_.insert(tu_main_funcs_[here_funcs_].second);
    UnitView& v = unit_views_[unit];
    if (!v.built) {
        UnorderedSet<String> seen;
        const StringView within = StringView(unit).substr(0, unit.find(':'));
        for (auto [m, same] : module_closure(unit, within, true, seen)) {
            for (const ModuleName& n : m->names)
                if (same || n.exported) v.names[n.sym].push_back(&n);
            for (const ModuleUsing& u : m->usings)
                if (same || u.exported) v.usings.push_back(u);
        }
        v.built = true;
    }
    auto list = [&](u32 sym) {
        if (v.listed.insert(sym).second) v.differ.push_back(sym);
    };
    if (!v.scanned) {
        for (const auto& [sym, names] : v.names)
            if (view_differs(sym, names)) list(sym);
        v.scanned = true;
    } else {
        for (usize i = v.locals; i < tu_local_.size(); ++i)
            if (v.names.contains(tu_local_[i].first)) list(tu_local_[i].first);
        for (usize i = v.funcs; i < tu_main_funcs_.size(); ++i)
            if (v.names.contains(tu_main_funcs_[i].first)) list(tu_main_funcs_[i].first);
    }
    v.locals = tu_local_.size(), v.funcs = tu_main_funcs_.size();
    return v;
}

bool Parser::view_differs(u32 sym, const Vec<const ModuleName*>& names) const {
    static const Vec<Entry> none;
    const Vec<Entry>& st = sym < table_.size() ? table_[sym] : none;
    auto holds = [](const Entry& e, const void* p) {
        if (e.p == p) return true;
        if (e.kind == EntryKind::Func)
            for (const Func* f = static_cast<const Func*>(e.p); f; f = f->next_overload)
                if (f == p) return true;
        return false;
    };
    // Something of the view that the table lacks, or a declaration of the current unit that the view lacks.
    for (const ModuleName* n : names) {
        const u32 ns = declares_function(n->entry) ? static_cast<Func*>(n->entry.p)->ns : n->entry.ns;
        if (!any_of(st, [&](const Entry& e) { return e.depth == 0 && e.ns == ns && holds(e, n->entry.p); })) return true;
    }
    for (const Entry& e : st) {
        if (e.depth != 0 || !here_.contains(e.p)) continue;
        auto in_view = [&](const void* p) {
            return any_of(names, [&](const ModuleName* n) { return n->entry.p == p; });
        };
        if (!in_view(e.p)) return true;
        if (e.kind == EntryKind::Func)
            for (const Func* f = static_cast<const Func*>(e.p)->next_overload; f; f = f->next_overload)
                if (!in_view(f)) return true;
    }
    return false;
}

void Parser::flip_view(View& v, bool on) {
    for (auto& [sym, entries] : v.saved) std::swap(table_[sym], entries);
    if (on)
        for (auto& [f, next] : v.links) std::swap(f->next_overload, next);
    else
        for (usize i = v.links.size(); i--;) std::swap(v.links[i].first->next_overload, v.links[i].second);
    direct_view(v, on);
}

void Parser::leave_views(usize mark) {
    while (views_.size() > mark) {
        View& v = *views_.back();
        if (module_view_ == &v) flip_view(v, false);
        module_view_ = v.below;
        if (module_view_) flip_view(*module_view_, true);
        context_unit_ = std::move(v.outer);
        note_lookup_change();
        views_.pop_back();
    }
}

// Each view is left with the scopes opened inside it already closed, as it would have been had nothing failed.
void Parser::unwind_views(usize mark, usize scopes) {
    while (views_.size() > mark) {
        while (scopes_.size() > std::max(views_.back()->scopes, scopes)) pop_scope();
        leave_views(views_.size() - 1);
    }
}

// [module.interface]: an exported using-declaration names only entities that other translation units may name.
void Parser::check_exported_using(const Entry& e, u32 name, SrcLoc loc) {
    auto external = [&](const void* p) { return !owner_of(p) || exported_.contains(p); };
    bool ok = e.kind == EntryKind::Namespace || external(e.p);
    if (e.kind == EntryKind::Func)
        for (const Func* f = static_cast<const Func*>(e.p); f && ok; f = f->next_overload)
            ok = f->runtime || (!(f->attrs & FnAttr::Internal) && external(f));
    if (!ok)
        fatal(loc, "cannot export '{}' by a using-declaration: it does not have external linkage", interner().name(name));
    fragment_only_.erase(e.p);  // exporting it is what lets importers use it
    if (e.kind == EntryKind::Func)
        for (const Func* f = static_cast<const Func*>(e.p)->next_overload; f; f = f->next_overload)
            fragment_only_.erase(f);
}

void Parser::concept_made(ConceptDef* cd, SrcLoc loc) {
    cd->local = !in_runtime() && (module_state_.attached() || (in_tu_main(loc) && !in_group_header(loc)));
    cd->unit = u32(tu_count_);
    cd->exported = exporting();
    cd->home = module_state_.unit.empty() ? 0 : interner().intern(module_state_.unit);
}

// [basic.link]: what a named module declares, another module or the global module cannot declare again.
// [module.interface]: a declaration may be exported only if the first one was.
void Parser::check_module_redeclaration(const void* prior, u32 name, SrcLoc loc) {
    if (in_runtime()) return;
    const u32 owner = owner_of(prior);
    if (owner != module_owner()
        && (imported_.contains(prior)
            || imported_names_.contains({u64(cur_ns_) << 32 | name, u64(reinterpret_cast<std::uintptr_t>(prior))})))
        fatal(loc, "'{}' is declared by a module: it cannot be declared again outside that module", interner().name(name));
    if (exporting() && !exported_.contains(prior))
        fatal(loc, "cannot export '{}': it was first declared without 'export'", interner().name(name));
}

// A constraint that names a concept the unit cannot see is an error: leaving it out would change what is called.
void Parser::check_hidden_concept(u32 sym, SrcLoc loc) {
    if (is_concept_sym(sym) && !in_runtime()) fatal(loc, "unknown type name '{}'", interner().name(sym));
}

bool Parser::concept_visible(const ConceptDef* c, usize k) {
    if (!c->local) return true;
    // Whether a unit of `module`, which imports `reach`, has it from an import.
    auto imported = [&](StringView module, const UnorderedSet<String>& reach) {
        if (!c->home) return false;
        StringView home = interner().name(c->home);
        return (c->exported || home.substr(0, home.find(':')) == module) && reach.contains(String(home));
    };
    if (!k || k >= tu_start_) return c->unit == tu_count_ || imported(module_state_.name, imported_modules_);
    auto after = std::upper_bound(module_spans_.begin(), module_spans_.end(), k,
                                  [](usize at, const ModuleSpan& s) { return at < s.begin; });
    if (after == module_spans_.begin() || k >= (after - 1)->end) return !c->home && c->expr_pos < k;
    const ModuleSpan& span = *(after - 1);
    if (c->unit == span.tu) return true;
    const StringView within = StringView(span.unit).substr(0, span.unit.find(':'));
    auto [reach, fresh] = unit_reach_.try_emplace(span.unit);
    if (fresh) module_closure(span.unit, within, true, reach->second);
    return imported(within, reach->second);
}

// The name goes into the table as if declared here, and on the lists that empty it again at the end of the unit.
void Parser::import_name(const ModuleName& n) {
    auto& st = table_[n.sym];
    Entry e = n.entry;  // with its place in the declaration order, which deferred parsing compares with
    if (!declares_function(e)) {
        if (any_of(st, [&](const Entry& x) { return x.depth == 0 && x.ns == e.ns && x.p == e.p; })) return;
        imported_names_.insert(name_key(n.sym, e));
        // Removed at the end of the unit by namespace and entity: a using-declaration may name the same entity.
        unit_undo_.push_back({UnitEdit::Entry, n.sym, e.p, e.ns});
        here_.insert(e.p);
        push_name(st, e);
        return;
    }
    Func* f = static_cast<Func*>(e.p);
    imported_names_.insert(name_key(n.sym, e));
    for (usize i = st.size(); i-- > 0;) {
        if (st[i].depth != 0 || st[i].ns != f->ns || st[i].kind != EntryKind::Func) continue;
        Func* last = static_cast<Func*>(st[i].p);
        while (last != f && last->next_overload) last = last->next_overload;
        if (last == f) return;
        imported_.insert(f);
        tu_main_funcs_.push_back({n.sym, f});
        last->next_overload = f;
        return;
    }
    imported_.insert(f);
    tu_main_funcs_.push_back({n.sym, f});
    st.push_back(e);
}

usize Parser::unit_begin() const { return max(tu_start_, user_start_); }

// [module.unit]: only preprocessing comes before `module;`, or before a module declaration without one. Tokens
// of included files, such as -include's, do not count.
void Parser::check_first_declaration(usize at, SrcLoc loc) {
    for (usize i = unit_begin(); i < at; ++i) {
        SrcLoc t = toks_[i].loc();
        const char* file = input_path;
        u32 line;
        if (!tu_main_lines_) map_line(t.line, &file, &line, false);  // one unit: the input file is its own
        if (tu_main_lines_ ? in_tu_main(t) : std::strcmp(file, input_path) == 0)
            fatal(loc, "a module declaration must come first, or end a global module fragment");
    }
}

// [module.import]: in a module unit the imports precede every other declaration. `at` is where this one starts.
void Parser::check_import_place(usize at, SrcLoc loc) {
    if (module_state_.name.empty()) return;
    if (at != module_state_.preamble) fatal(loc, "an import must precede the other declarations of its module unit");
    module_state_.preamble = pos_;
}

// [module.interface]: `export` belongs to the purview of an interface unit, outside unnamed namespaces.
void Parser::check_export(SrcLoc loc) {
    if (module_state_.name.empty()) fatal(loc, "'export' outside a module unit");
    if (!module_state_.interface_unit)
        fatal(loc, "'export' in a module implementation unit: only an interface unit exports");
    if (module_state_.exporting) fatal(loc, "'export' inside an exported declaration");
    for (u32 n = cur_ns_; n; n = nss_[n].parent)
        if (!nss_[n].sym) fatal(loc, "'export' in an unnamed namespace");
}

// What is exported cannot have internal linkage: looks at the declaration that starts here, itself or inside an
// exported block or namespace.
void Parser::check_exported() {
    usize i = pos_ + (is(Tok::KwInline) && peek(1).kind == Tok::KwNamespace);
    if (toks_[i].kind == Tok::KwNamespace && toks_[i + 1].kind == Tok::LBrace)
        fatal(peek().loc(), "an unnamed namespace cannot be exported");
    // Its specifiers, up to what follows the name it declares; template parameter lists are skipped.
    for (int angles = 0;; ++i) {
        Tok t = toks_[i].kind;
        if (t == Tok::Eof || t == Tok::Semi || t == Tok::LBrace) return;
        if (t == Tok::Lt) ++angles;
        else if (t == Tok::Gt) --angles;
        else if (t == Tok::Shr) angles -= 2;
        if (angles > 0) continue;
        if (t == Tok::LParen || t == Tok::Assign) return;
        if (t == Tok::KwStatic)
            fatal(toks_[i].loc(), "an entity with internal linkage cannot be exported: remove 'static'");
    }
}

void Parser::unknown_module(const String& name, SrcLoc loc, const char* why) {
    if (auto* missing = parse_setup.missing_interfaces)
        if (auto it = missing->find(name); it != missing->end())
            fatal(loc, "module '{}' has no compiled interface '{}': compile its interface unit first", name, it->second);
    fatal(loc, "module '{}' {}", name, why);
}

// Importers check declarations and templates. A function's body only the link needs, unless it is part of a template,
// or constant evaluation or return type deduction can ask for it.
bool Parser::omittable_body(const Func* f) const {
    return cxx() && !module_state_.unit.empty() && !in_runtime() && !fn_ && outer_bodies_.empty()
        && instantiating_.empty() && !in_template_code() && !f->tmpl_inst && f->constexpr_kind < 2
        && f->ty->base != auto_ret_ && f->ty->base != auto_ref_ret_ && f->ty->base != decltype_auto_ret_
        && !(f->attrs & FnAttr::Naked);
}

bool Parser::omitted_definition() {
    if (!is(Tok::Ident) || interner().name(peek().sym) != omitted_body_mark) return false;
    next();
    expect(Tok::Semi);
    return true;
}

// The body that began at token `from` and has just been read.
void Parser::omit_body(usize from, bool out_of_class) {
    prog_.omitted_bodies.push_back({toks_[from].loc(), toks_[pos_ - 1].loc(), out_of_class});
}

}  // namespace Ftl

}  // extern "C++"
