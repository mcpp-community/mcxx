// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

// Formatting and vectorizable data loops. Usage: streams format|pipeline N. Each prints a checksum.
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <format>
#include <numeric>
#include <string>
#include <string_view>
#include <vector>

using u64 = std::uint64_t;

// n records formatted into one buffer and hashed.
static u64 format(u64 n) {
    std::string out;
    u64 hash = 1469598103934665603ull;
    for (u64 i = 0; i < n; ++i) {
        out.clear();
        std::format_to(std::back_inserter(out), "{},{:08x},{:.3f},{}", i, static_cast<unsigned>(i * 2654435761u),
                       static_cast<double>(i % 100000) / 8.0, i % 3 ? "ok" : "retry");
        out += std::to_string(i * 7);
        for (unsigned char c : out) hash = (hash ^ c) * 1099511628211ull;
    }
    return hash;
}

// Columns of a table: a filter, a map and reductions, repeated.
static u64 pipeline(u64 rounds) {
    constexpr std::size_t size = 1 << 20;
    std::vector<std::int32_t> price(size), quantity(size), total(size);
    std::vector<float> weight(size), scaled(size);
    for (std::size_t i = 0; i < size; ++i) {
        price[i] = static_cast<std::int32_t>(i * 37 % 1000);
        quantity[i] = static_cast<std::int32_t>(i * 91 % 17);
        weight[i] = static_cast<float>(i % 256) * 0.25f;
    }
    u64 check = 0;
    for (u64 r = 0; r < rounds; ++r) {
        for (std::size_t i = 0; i < size; ++i) total[i] = price[i] * quantity[i] + static_cast<std::int32_t>(r & 7);
        for (std::size_t i = 0; i < size; ++i) scaled[i] = weight[i] * 1.5f + 2.0f;
        std::int64_t sum = 0;
        for (std::size_t i = 0; i < size; ++i) sum += total[i] > 4000 ? total[i] : 0;
        std::int32_t top = 0;
        for (std::size_t i = 0; i < size; ++i) top = std::max(top, total[i] ^ quantity[i]);
        check = check * 31 + static_cast<u64>(sum) + static_cast<u64>(top) + static_cast<u64>(scaled[r % size] * 4);
        price[r % size] += 1;
    }
    return check;
}

int main(int argc, char** argv) {
    if (argc != 3) return 2;
    const std::string_view what = argv[1];
    const u64 n = std::strtoull(argv[2], nullptr, 10);
    u64 result;
    if (what == "format") result = format(n);
    else if (what == "pipeline") result = pipeline(n);
    else return 2;
    std::printf("%llu\n", static_cast<unsigned long long>(result));
}
