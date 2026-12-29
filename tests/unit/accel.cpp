// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

// The parts of build acceleration on their own.
import std;
import mcpplibs.mtest;
import ftlc.driver;

using namespace mcpplibs::mtest;

namespace {

UTest jobs{"fork_each runs every job and says which passed", [] {
    const auto passed = Ftl::Accel::fork_each(5, 2, [](auto i) { return int(i == 3); });
    expect(fatal(eq(passed.size(), 5uz)));
    for (std::size_t i = 0; i < passed.size(); ++i) expect((passed[i] != 0) == (i != 3)) << i;
}};

UTest sealed{"a sealed cache entry comes back whole, and damage is rejected", [] {
    std::string entry = "MAGIC-1\nbody";
    Ftl::BuildCache::seal(entry);
    std::string_view body;
    expect(fatal(Ftl::BuildCache::unseal(entry, "MAGIC-1\n", body)));
    expect(eq(std::string(body), std::string("body")));
    expect(!Ftl::BuildCache::unseal(entry, "MAGIC-2\n", body)) << "another kind of entry";
    entry[10] ^= 1;
    expect(!Ftl::BuildCache::unseal(entry, "MAGIC-1\n", body)) << "a changed byte";
}};

// A header's declarations are preprocessed in the first unit that reads it, so only a check that parses that unit has
// them.
UTest shared{"a shared check takes on a unit only where it parses the first reader of each of its headers", [] {
    // Units 0 and 1 read header 7, unit 0 first. Unit 2 imports unit 0.
    const std::vector<std::vector<std::uint32_t>> headers{{7}, {7}, {}};
    Ftl::Accel::SharedCheck check;
    check.headers = &headers;
    check.add(0, {0});
    check.add(1, {1});
    check.add(2, {0, 2});
    check.place({0, 1, 2});
    expect(eq(check.standing.at(0), std::uint64_t{0b101})) << "unit 1 does not parse unit 0, which reads its header";
    check.place({1, 0, 2});
    expect(eq(check.standing.at(0), std::uint64_t{0b010})) << "with unit 1 first, only it has the header";
}};

UTest parse_order{"a shared check holds each module's units in the order of each unit it takes on", [] {
    // Units 0 to 2 are of one module, unit 3 of none.
    constexpr auto none = Ftl::Accel::SharedOrder::none;
    Ftl::Accel::SharedOrder order({0, 0, 0, none}, {{}, {}, {}, {}});
    expect(order.admit({0, 1, 3}));
    expect(!order.admit({1, 0})) << "the first parses 0 before 1";
    expect(order.admit({3, 1})) << "units of different modules may be either way round";
    expect(order.admit({2, 1}));
    expect(order.order() == std::vector<std::uint32_t>{3, 0, 2, 1}) << "what more parse first, as far as that allows";

    // Unit 1 imports unit 0, and more checks parse unit 2.
    Ftl::Accel::SharedOrder imports({none, none, none}, {{}, {0}, {}});
    expect(imports.admit({0, 1}));
    expect(imports.admit({2}));
    expect(imports.admit({2}));
    expect(imports.order() == std::vector<std::uint32_t>{2, 0, 1});
}};

}
