// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

// Module units as whole files: the module a file declares and what it imports, the entries a link summary keeps of
// that, the order imports put units in, P1689 dependency files, and the module mapper that names compiled interfaces.
//
// A compiled interface (a BMI) is the unit record ftlc -c writes into an object: FTLC compiles
// every unit of a program together when it links, so importing a module is parsing its interface
// unit again, before the importer.

export module ftlc.cppiso.modules:unit;

import std.compat;
import ftlc.base;

export namespace Ftl {

struct ModuleDecls {
    String name;            // "m" or "m:part"; empty outside a module unit
    bool exported = false;  // `export module`
    Vec<String> imports;    // full names; an implementation unit imports its primary interface

    // Other units can import this one: a primary interface unit or a partition.
    bool importable() const { return !name.empty() && (exported || name.find(':') != String::npos); }
};

// `import std;` is FTLC's own: it needs no interface unit.
inline bool is_std_module(StringView name) { return name == "std" || name == "std.compat"; }

// Calls `comment` for each comment and `literal` for the contents of each string and character literal, with the
// range in the text.
void scan_non_code(StringView s, auto&& comment, auto&& literal) {
    usize n = s.size();
    auto ident = [&](usize k) { return is_ident_char(s[k]); };
    // A ' after u, U, L or u8 opens a literal; after any other letter or digit it separates digits.
    auto separator = [&](usize i) {
        if (i == 0 || !ident(i - 1)) return false;
        usize b = i;
        while (b > 0 && ident(b - 1)) --b;
        StringView word = s.substr(b, i - b);
        return word != "u" && word != "U" && word != "L" && word != "u8";
    };
    for (usize i = 0; i < n;) {
        char c = s[i];
        if (c == '/' && i + 1 < n && s[i + 1] == '/') {
            usize e = i + 2;
            while (e < n && !(s[e] == '\n' && s[e - 1] != '\\')) ++e;
            comment(i, e), i = e;
        } else if (c == '/' && i + 1 < n && s[i + 1] == '*') {
            usize e = s.find("*/", i + 2);
            e = e == StringView::npos ? n : e + 2;
            comment(i, e), i = e;
        } else if (c == '"' && i > 0 && s[i - 1] == 'R') {
            usize open = s.find('(', i + 1);
            if (open == StringView::npos) break;
            String close = ")" + String(s.substr(i + 1, open - i - 1)) + "\"";
            usize e = s.find(close, open + 1);
            e = e == StringView::npos ? n : e + close.size();
            literal(i + 1, min(e - 1, n)), i = e;
        } else if (c == '"' || (c == '\'' && !separator(i))) {
            usize e = i + 1;
            while (e < n && s[e] != c && s[e] != '\n') e += s[e] == '\\' ? 2 : 1;
            literal(i + 1, min(e, n)), i = e + 1;
        } else ++i;
    }
}

// Blanks a range, keeping its line breaks.
inline void blank_range(String& text, usize from, usize to) {
    for (usize k = from; k < min(to, text.size()); ++k)
        if (text[k] != '\n') text[k] = ' ';
}

// The text with comments and the contents of string and character literals blanked.
inline String blank_non_code(StringView s) {
    String out(s);
    auto blank = [&](usize from, usize to) { blank_range(out, from, to); };
    scan_non_code(s, blank, blank);
    return out;
}


// The module declarations of a source file. Conditional directives are not evaluated unless the
// text is already preprocessed; the parser checks the declarations it really reaches.
inline ModuleDecls scan_module_decls(StringView src) {
    ModuleDecls r;
    if (!src.contains("module") && !src.contains("import")) return r;
    String code = blank_non_code(src);
    StringView c = code;
    auto space = [](char ch) { return ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n'; };
    for (usize line = 0; line < c.size();) {
        usize i = line;
        line = min(c.find('\n', line), c.size() - 1) + 1;
        auto word = [&](StringView w) {
            usize k = i;
            while (k < c.size() && space(c[k])) ++k;
            if (c.substr(k, w.size()) != w || (k + w.size() < c.size() && is_ident_char(c[k + w.size()]))) return false;
            i = k + w.size();
            return true;
        };
        // A declaration starts on its line: looking further for every line of a long blanked
        // literal would be quadratic.
        while (i < c.size() && (c[i] == ' ' || c[i] == '\t')) ++i;
        if (i >= c.size() || (c[i] != 'e' && c[i] != 'm' && c[i] != 'i')) continue;
        bool exported = word("export"), is_module = word("module");
        if (!is_module && !word("import")) continue;
        String name;
        usize e = i;
        for (; e < c.size() && (is_ident_char(c[e]) || c[e] == '.' || c[e] == ':' || space(c[e])); ++e)
            if (!space(c[e])) name += c[e];
        // `module;`, `module :private;` and header units declare nothing here.
        if (e >= c.size() || (c[e] != ';' && c[e] != '[') || name.empty()) continue;
        if (is_module) {
            if (name[0] != ':') r.name = name, r.exported = exported;
        } else {
            if (name[0] == ':') name = r.name.substr(0, r.name.find(':')) + name;
            r.imports.push_back(name);
        }
    }
    if (!r.name.empty() && !r.importable()) r.imports.insert(r.imports.begin(), r.name);
    return r;
}

// `import std;` and `import std.compat;` export no macros. A unit that imports one of them and has no #include of
// its own sees none of the library's: not its macros, its constants or errno. With `import std;` alone it does not see
// the C names in the global namespace either ([std.modules]).
enum LibraryNames : u8 { sees_library = 0, sees_no_macros = 1, sees_no_global_names = 2 };
inline u8 hidden_library_names(StringView src) {
    Vec<String> imports = scan_module_decls(src).imports;
    if (!any_of(imports, [](const String& m) { return is_std_module(m); })) return sees_library;
    String code = blank_non_code(src);
    for (usize i = code.find('#'); i != String::npos; i = code.find('#', i + 1)) {
        usize k = code.find_first_not_of(" \t", i + 1);
        if (k != String::npos && StringView(code).substr(k).starts_with("include")) return sees_library;
    }
    return contains(imports, String("std.compat")) ? sees_no_macros : sees_no_global_names;
}

// -fmodule-mapper=FILE, as GCC reads it: `$root DIR` and `NAME PATH` lines. A module the file
// does not name is DIR/NAME.gcm, with ':' written '-'.
struct ModuleMapper {
    String root = "gcm.cache";
    UnorderedMap<String, String> paths;

    void read(StringView text) {
        for (usize a = 0, b; a < text.size(); a = b + 1) {
            b = min(text.find('\n', a), text.size());
            StringView line = text.substr(a, b - a);
            usize sp = line.find(' ');
            if (sp == StringView::npos) continue;
            StringView key = line.substr(0, sp), value = line.substr(sp + 1);
            while (!value.empty() && (value.back() == ' ' || value.back() == '\r')) value.remove_suffix(1);
            if (key == "$root") root = String(value);
            else paths[String(key)] = String(value);
        }
    }

    String path(const String& module) const {
        String p;
        if (auto it = paths.find(module); it != paths.end()) p = it->second;
        else {
            p = module + ".gcm";
            for (char& ch : p)
                if (ch == ':') ch = '-';
        }
        return p.starts_with('/') ? p : root + "/" + p;
    }
};

// The entries a link summary keeps of a unit's module declarations: the module it provides and those it imports.
inline constexpr StringView module_symbol = "module:";

inline void add_summary_entries(String& defs, String& undefs, const ModuleDecls& decls) {
    if (decls.importable()) defs += String(module_symbol) + decls.name + "\n";
    for (const String& m : decls.imports)
        if (!is_std_module(m)) undefs += String(module_symbol) + m + "\n";
}

inline ModuleDecls decls_from_summary(StringView defs, StringView undefs) {
    auto modules = [](StringView entries, auto&& each) {
        for (usize a = 0, b; a < entries.size(); a = b + 1) {
            b = min(entries.find('\n', a), entries.size());
            StringView line = entries.substr(a, b - a);
            if (line.starts_with(module_symbol)) each(line.substr(module_symbol.size()));
        }
    };
    ModuleDecls d;
    modules(defs, [&](StringView n) { d.name = n, d.exported = true; });
    modules(undefs, [&](StringView n) { d.imports.push_back(String(n)); });
    return d;
}

// The order of units in which each follows the interface units it imports, else as given. `name(k)` names unit k in
// the errors.
Vec<usize> import_order(const Vec<ModuleDecls>& decls, auto&& name) {
    UnorderedMap<String, usize> provider;
    for (usize k = 0; k < decls.size(); ++k) {
        if (!decls[k].importable()) continue;
        if (auto [it, fresh] = provider.try_emplace(decls[k].name, k); !fresh)
            fatal("module '%s' is declared by both '%s' and '%s'", decls[k].name.c_str(), name(it->second), name(k));
    }
    Vec<u8> state(decls.size());
    Vec<usize> order;
    auto visit = [&](this auto&& self, usize k) -> void {
        if (state[k] == 2) return;
        if (state[k] == 1) fatal("'%s': module imports form a cycle", name(k));
        state[k] = 1;
        for (const String& m : decls[k].imports)
            if (auto it = provider.find(m); it != provider.end() && it->second != k) self(it->second);
        state[k] = 2;
        order.push_back(k);
    };
    for (usize k = 0; k < decls.size(); ++k) visit(k);
    return order;
}

// The P1689 dependency file of one translation unit.
inline String p1689_rules(StringView target, const ModuleDecls& decls) {
    auto quoted = [](StringView s) {
        String q = "\"";
        for (char ch : s) {
            if (ch == '"' || ch == '\\') q += '\\';
            q += ch;
        }
        return q + "\"";
    };
    String out = "{\"rules\":[{\"primary-output\":" + quoted(target);
    if (decls.importable())
        out += ",\"provides\":[{\"logical-name\":" + quoted(decls.name)
             + ",\"is-interface\":" + (decls.exported ? "true" : "false") + "}]";
    for (usize k = 0; k < decls.imports.size(); ++k)
        out += (k ? "," : ",\"requires\":[") + String("{\"logical-name\":") + quoted(decls.imports[k]) + "}";
    if (!decls.imports.empty()) out += "]";
    return out + "}],\"version\":0,\"revision\":0}\n";
}

}  // namespace Ftl
