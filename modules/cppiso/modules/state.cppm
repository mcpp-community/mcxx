// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

export module ftlc.cppiso.modules:state;

import std.compat;
import ftlc.base;

export namespace Ftl {

// The modules of a program as the parser reads its units one after another. They share one name table, so what an
// interface unit declares stays visible to the units after it.
struct ModuleState {
    usize preamble = 0;           // where a module unit's next import may start
    usize fragment = 0;           // past the last `module;`
    String declared;              // the name in the current unit's module declaration
    bool interface_unit = false;  // which says `export module`
    UnorderedSet<String> internal_partitions;  // partitions that are implementation units
    String name;                      // the module of the current unit, without a partition
    bool exports = false;             // later units import it: what it declares stays visible
    usize pos = 0;                    // where its purview starts
    String unit;                      // its name with the partition, if importers can name it
    bool exporting = false;           // the declaration being read is exported
    i64 unbraced_export = -1;         // the namespace of the `export` without braces being read
    bool global_linkage = false;      // inside a linkage specification, which attaches to the global module
    UnorderedSet<String> importable;  // the importable modules of the units so far
    // The namespaces an exported using-declaration brought a class into. Every unit sees the class under that name; the
    // class keeps its own visibility, so one a global module fragment declared stays hidden under its global name.
    UnorderedMap<const void*, Vec<u32>> reexported;

    // Whether what is declared now belongs to the named module: a different entity from others of its name.
    bool attached() const { return !name.empty() && !global_linkage; }
    void end_unit() { exports = false, name.clear(), unit.clear(); }
    bool reexports(const void* p, u32 ns) const {
        if (reexported.empty()) return false;
        auto it = reexported.find(p);
        return it != reexported.end() && any_of(it->second, [&](u32 k) { return k == ns; });
    }
};

}  // namespace Ftl
