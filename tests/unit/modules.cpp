// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

// Module units as whole files: ftlc.cppiso.modules on its own.
import std;
import mcpplibs.mtest;
import ftlc.driver;

using namespace mcpplibs::mtest;

namespace {

std::string joined(const Vec<String>& names) {
    std::string all;
    for (const auto& n : names) all += std::string(n) + " ";
    return all;
}

Ftl::ModuleDecls scan(std::string_view source) { return Ftl::scan_module_decls(source); }

UTest declarations{"a file's module declaration and imports are read", [] {
    const auto d = scan("module;\n#include <x>\nexport module a.b:p;\nimport :q;\nexport import c;\nimport std;\n");
    expect(eq(std::string(d.name), std::string("a.b:p")));
    expect(d.exported);
    expect(d.importable());
    expect(eq(joined(d.imports), std::string("a.b:q c std ")));
}};

UTest implementation{"an implementation unit imports its interface first", [] {
    const auto d = scan("module m;\nimport n;\n");
    expect(!d.importable());
    expect(eq(joined(d.imports), std::string("m n ")));
}};

UTest hidden{"a declaration in a comment or a string is none", [] {
    const auto d = scan("// import a;\n/* export module b; */\nconst char* s = R\"(\nimport c;\n)\";\n");
    expect(d.name.empty() && d.imports.empty()) << joined(d.imports);
}};

UTest summary{"a link summary keeps what a unit provides and imports, without std", [] {
    String defs, undefs;
    Ftl::add_summary_entries(defs, undefs, scan("export module m;\nimport n;\nimport std;\n"));
    const auto d = Ftl::decls_from_summary(defs, undefs);
    expect(eq(std::string(d.name), std::string("m")));
    expect(d.importable());
    expect(eq(joined(d.imports), std::string("n ")));
}};

UTest order{"units follow what they import, else keep their order", [] {
    Vec<Ftl::ModuleDecls> decls;
    for (const auto* source : {"import b;\n", "export module a;\n", "export module b;\nimport a;\n", "int x;\n"})
        decls.push_back(scan(source));
    const auto at = Ftl::import_order(decls, [](auto) { return "unit"; });
    expect(eq(at.size(), 4uz));
    expect(at == decltype(at){1, 2, 0, 3});
}};

UTest p1689{"a P1689 rule names what a unit provides and requires", [] {
    const auto rule = std::string(Ftl::p1689_rules("a.o", scan("export module m;\nimport n;\n")));
    expect(eq(rule, std::string("{\"rules\":[{\"primary-output\":\"a.o\",\"provides\":[{\"logical-name\":\"m\","
                                "\"is-interface\":true}],\"requires\":[{\"logical-name\":\"n\"}]}],"
                                "\"version\":0,\"revision\":0}\n")));
}};

UTest mapper{"a module mapper names compiled interfaces", [] {
    Ftl::ModuleMapper m;
    expect(eq(std::string(m.path("a:b")), std::string("gcm.cache/a-b.gcm")));
    m.read("$root out\nx /abs/x.bmi\ny y.bmi\n");
    expect(eq(std::string(m.path("x")), std::string("/abs/x.bmi")));
    expect(eq(std::string(m.path("y")), std::string("out/y.bmi")));
}};

}
