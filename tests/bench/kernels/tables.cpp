// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

// Hash tables beyond the five kernels: a table far larger than the caches, and long string keys.
// Usage: tables large|long N. Each prints a checksum that does not depend on iteration order.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

using u64 = std::uint64_t;

struct Lcg {
    u64 s;
    u64 next() {
        s = s * 6364136223846793005ull + 1442695040888963407ull;
        return s >> 33;
    }
};

// n random keys inserted, then 2n lookups, half of them present; every tenth erased and looked up again.
static u64 large(u64 n) {
    std::unordered_map<u64, u64> m;
    Lcg rng{1};
    std::vector<u64> keys;
    keys.reserve(n);
    for (u64 i = 0; i < n; ++i) {
        u64 k = (rng.next() << 31) ^ rng.next();
        keys.push_back(k);
        m[k] += i;
    }
    u64 sum = m.size();
    Lcg probe{2};
    for (u64 i = 0; i < 2 * n; ++i) {
        u64 k = i % 2 ? keys[probe.next() % n] : (probe.next() << 31) ^ probe.next();
        if (auto it = m.find(k); it != m.end()) sum = sum * 31 + it->second;
    }
    for (u64 i = 0; i < n; i += 10) m.erase(keys[i]);
    for (u64 i = 0; i < n; i += 5) sum += m.count(keys[i]);
    return sum + m.size();
}

// Keys of 24 to 40 characters: the set of n, then 10n lookups.
static u64 long_keys(u64 n) {
    std::vector<std::string> keys;
    keys.reserve(n);
    Lcg rng{3};
    for (u64 i = 0; i < n; ++i) {
        std::string k = "/srv/data/objects/" + std::to_string(rng.next()) + "/" + std::to_string(i);
        keys.push_back(std::move(k));
    }
    std::unordered_set<std::string> set;
    for (const std::string& k : keys) set.insert(k);
    u64 found = set.size();
    Lcg probe{4};
    for (u64 i = 0; i < 10 * n; ++i) {
        const std::string& k = keys[probe.next() % n];
        found += set.count(k);
        if (i % 64 == 0) found += set.contains(k + "x");
    }
    return found;
}

int main(int argc, char** argv) {
    if (argc != 3) return 2;
    const std::string_view what = argv[1];
    const u64 n = std::strtoull(argv[2], nullptr, 10);
    u64 result;
    if (what == "large") result = large(n);
    else if (what == "long") result = long_keys(n);
    else return 2;
    std::printf("%llu\n", static_cast<unsigned long long>(result));
}
