// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

// A compile-time heavy unit: constexpr tables, recursive templates and variants. Its run is short.
// Usage: templates run N. Prints a checksum.
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

using u64 = std::uint64_t;

constexpr std::size_t limit = 20000;

constexpr auto primes_below() {
    std::array<bool, limit> composite{};
    std::array<u64, 2300> primes{};
    std::size_t count = 0;
    for (std::size_t i = 2; i < limit; ++i) {
        if (composite[i]) continue;
        primes[count++] = i;
        for (std::size_t j = i * i; j < limit; j += i) composite[j] = true;
    }
    return std::pair{primes, count};
}
constexpr auto prime_table = primes_below();

template <int N> struct Record {
    u64 key = N;
    std::string name = std::to_string(N);
    std::map<int, std::vector<Record<N - 1>>> children;
    u64 weigh(u64 x) const { return x * key + name.size(); }
};
template <> struct Record<0> {
    u64 weigh(u64 x) const { return x; }
};

template <int... I> u64 records(u64 x, std::integer_sequence<int, I...>) {
    std::tuple<Record<I + 1>...> all;
    std::apply([&](const auto&... r) { ((x = r.weigh(x)), ...); }, all);
    return x;
}

template <int N> struct Tag {
    static constexpr u64 value = prime_table.first[N % prime_table.second];
};

template <int... I> u64 visit_all(u64 x, std::integer_sequence<int, I...>) {
    using Any = std::variant<Tag<I>...>;
    std::vector<Any> items{Any(Tag<I>{})...};
    for (u64 r = 0; r < 8; ++r)
        for (const Any& a : items) x = std::visit([&](auto t) { return x * 31 + decltype(t)::value; }, a);
    return x;
}

int main(int argc, char** argv) {
    if (argc != 3) return 2;
    const u64 n = std::strtoull(argv[2], nullptr, 10);
    u64 x = n;
    for (u64 i = 0; i < n; ++i) x += records(i, std::make_integer_sequence<int, 48>{});
    x = visit_all(x, std::make_integer_sequence<int, 96>{});
    x = x * 31 + prime_table.second;
    std::printf("%llu\n", static_cast<unsigned long long>(x));
}
