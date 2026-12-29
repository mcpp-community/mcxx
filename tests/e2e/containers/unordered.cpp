// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

// The unordered containers against ordered models, through the whole of their interface. Prints "ok".
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#define CHECK(x)                                                \
    do {                                                        \
        if (!(x)) {                                             \
            std::printf("failed at line %d\n", __LINE__);       \
            std::exit(1);                                       \
        }                                                       \
    } while (false)

using u64 = std::uint64_t;

struct Lcg {
    u64 s;
    u64 next() {
        s = s * 6364136223846793005ull + 1442695040888963407ull;
        return s >> 33;
    }
};

// Every bucket holds the elements that say they are in it, and together they hold all of them.
template <class C> void buckets(const C& c) {
    std::size_t total = 0;
    for (std::size_t i = 0; i < c.bucket_count(); ++i) {
        std::size_t here = 0;
        for (auto it = c.begin(i); it != c.end(i); ++it, ++here) {
            if constexpr (requires { it->first; }) CHECK(c.bucket(it->first) == i);
            else CHECK(c.bucket(*it) == i);
        }
        CHECK(here == c.bucket_size(i));
        total += here;
    }
    CHECK(total == c.size());
    CHECK(c.load_factor() <= c.max_load_factor() + 1e-6f);
}

template <class M, class Model> void same(const M& m, const Model& model) {
    CHECK(m.size() == model.size());
    std::size_t seen = 0;
    for (const auto& [k, v] : m) {
        auto it = model.find(k);
        CHECK(it != model.end() && it->second == v);
        ++seen;
    }
    CHECK(seen == model.size());
}

// Random inserts, erases, lookups, rehashes and clears, checked against an ordered map.
template <class Hash, class Key> void churn(u64 seed, u64 keys, int steps, Key key) {
    std::unordered_map<decltype(key(0)), int, Hash> m;
    std::map<decltype(key(0)), int> model;
    Lcg rng{seed};
    for (int i = 0; i < steps; ++i) {
        const auto k = key(rng.next() % keys);
        switch (rng.next() % 16) {
        case 0: case 1: case 2: case 3: m[k] += i, model[k] += i; break;
        case 4: case 5: CHECK(m.emplace(k, i).second == model.emplace(k, i).second); break;
        case 6: CHECK(m.try_emplace(k, i).second == model.try_emplace(k, i).second); break;
        case 7: case 8: CHECK(m.erase(k) == model.erase(k)); break;
        case 9:
            if (auto it = m.find(k); it != m.end()) {
                m.erase(it);
                model.erase(k);
            }
            break;
        case 10: {
            auto it = m.find(k);
            auto other = model.find(k);
            CHECK((it == m.end()) == (other == model.end()));
            if (it != m.end()) CHECK(it->second == other->second);
            break;
        }
        case 11: CHECK(m.count(k) == model.count(k) && m.contains(k) == model.contains(k)); break;
        case 12: if (rng.next() % 64 == 0) m.clear(), model.clear(); break;
        case 13: if (rng.next() % 32 == 0) m.rehash(rng.next() % (2 * keys)); break;
        case 14: if (rng.next() % 32 == 0) m.reserve(rng.next() % keys); break;
        default: if (rng.next() % 256 == 0) m.max_load_factor(rng.next() % 2 ? 0.25f : 1.0f); break;
        }
        CHECK(m.size() == model.size());
        if (i % 997 == 0) same(m, model), buckets(m);
    }
    same(m, model);
    buckets(m);
    auto copy = m;
    same(copy, model);
    CHECK(copy == m);
    auto moved = std::move(copy);
    same(moved, model);
    std::unordered_map<decltype(key(0)), int, Hash> other;
    other.swap(moved);
    same(other, model);
    CHECK(moved.empty());
    moved = other;
    CHECK(moved == m);
}

struct Constant {
    std::size_t operator()(u64) const { return 42; }
};
struct Three {
    std::size_t operator()(u64 k) const { return k % 3; }
};

// Equal keys stay together, and every operation keeps the counts of a multiset.
template <class Hash> void multi(u64 seed, u64 keys, int steps) {
    std::unordered_multimap<u64, int, Hash> m;
    std::multimap<u64, int> model;
    std::unordered_multiset<u64, Hash> s;
    std::multiset<u64> sm;
    Lcg rng{seed};
    auto grouped = [&] {
        std::set<u64> closed;
        u64 last = ~0ull;
        for (const auto& [k, v] : m) {
            if (k != last) CHECK(closed.insert(k).second);
            last = k;
        }
    };
    for (int i = 0; i < steps; ++i) {
        const u64 k = rng.next() % keys;
        switch (rng.next() % 8) {
        case 0: case 1: m.insert({k, i}), model.insert({k, i}), s.insert(k), sm.insert(k); break;
        case 2:
            if (auto at = m.find(k); at != m.end()) m.insert(at, {k, i});
            else m.emplace(k, i);
            model.insert({k, i});
            s.emplace(k), sm.insert(k);
            break;
        case 3: CHECK(m.erase(k) == model.erase(k)); CHECK(s.erase(k) == sm.erase(k)); break;
        case 4: {
            // erase one element of the group, at its start or further in
            auto [first, last] = m.equal_range(k);
            if (first == last) break;
            std::size_t skip = rng.next() % static_cast<std::size_t>(std::distance(first, last));
            std::advance(first, skip);
            const int v = first->second;
            m.erase(first);
            auto [a, b] = model.equal_range(k);
            while (a != b && a->second != v) ++a;
            CHECK(a != b);
            model.erase(a);
            if (auto it = s.find(k); it != s.end()) s.erase(it), sm.erase(sm.find(k));
            break;
        }
        case 5: {
            CHECK(m.count(k) == model.count(k) && s.count(k) == sm.count(k));
            auto [first, last] = m.equal_range(k);
            std::multiset<int> a, b;
            for (; first != last; ++first) {
                CHECK(first->first == k);
                a.insert(first->second);
            }
            for (auto [x, y] = model.equal_range(k); x != y; ++x) b.insert(x->second);
            CHECK(a == b);
            break;
        }
        case 6: if (rng.next() % 64 == 0) m.clear(), model.clear(), s.clear(), sm.clear(); break;
        default: if (rng.next() % 32 == 0) m.rehash(rng.next() % (4 * keys)); break;
        }
        CHECK(m.size() == model.size() && s.size() == sm.size());
        if (i % 499 == 0) grouped(), buckets(m), buckets(s);
    }
    grouped();
    buckets(m);
    buckets(s);
    auto copy = m;
    CHECK(copy == m);
    CHECK(copy.size() == model.size());
}

struct Transparent {
    using is_transparent = void;
    std::size_t operator()(std::string_view s) const { return std::hash<std::string_view>{}(s); }
};

static void strings() {
    std::unordered_map<std::string, int> m;
    std::unordered_set<std::string, Transparent, std::equal_to<>> t;
    for (int i = 0; i < 3000; ++i) {
        std::string k = i % 2 ? "k" + std::to_string(i) : "a key that does not fit inline " + std::to_string(i);
        m[k] = i;
        t.insert(k);
    }
    CHECK(m.size() == 3000 && t.size() == 3000);
    for (int i = 0; i < 3000; ++i) {
        std::string k = i % 2 ? "k" + std::to_string(i) : "a key that does not fit inline " + std::to_string(i);
        CHECK(m.at(k) == i && m.find(k.c_str())->second == i && t.contains(std::string_view(k)));
    }
    CHECK(m["a key that does not fit inline 0"] == 0);
    CHECK(!m.contains("nothing") && !t.contains("nothing"));
    buckets(m);
}

// References and pointers stay valid through growth.
static void stable() {
    std::unordered_map<int, std::string> m;
    std::vector<std::pair<const int, std::string>*> at;
    for (int i = 0; i < 2000; ++i) at.push_back(&*m.emplace(i, std::to_string(i)).first);
    for (int i = 0; i < 100000; ++i) m.emplace(10000 + i, "x");
    for (int i = 0; i < 2000; ++i) CHECK(at[i]->first == i && at[i]->second == std::to_string(i) && &*m.find(i) == at[i]);
}

static void nodes() {
    std::unordered_map<int, int> a, b;
    std::unordered_multimap<int, int> c;
    for (int i = 0; i < 100; ++i) a[i] = i, b[i + 50] = -i, c.insert({i % 10, i});
    auto node = a.extract(7);
    CHECK(!node.empty() && node.key() == 7 && !a.contains(7));
    node.key() = 1000;
    CHECK(a.insert(std::move(node)).inserted && a.at(1000) == 7);
    a.merge(b);
    CHECK(a.size() == 150 && b.size() == 50);
    a.merge(c);
    CHECK(a.size() == 151 && c.size() == 99);  // one element of key 7, which `a` had given away
    std::unordered_multimap<int, int> d;
    d.merge(c);
    CHECK(d.size() == 99 && c.empty() && d.count(3) == 10 && d.count(7) == 9);
    auto one = d.extract(d.find(3));
    CHECK(d.count(3) == 9);
    d.insert(std::move(one));
    CHECK(d.count(3) == 10);
    buckets(a), buckets(b), buckets(d);
    CHECK(std::erase_if(a, [](const auto& kv) { return kv.first % 2 == 0; }) == 76);
    CHECK(a.size() == 75);
}

static long live = 0;
template <class T> struct Counting {
    using value_type = T;
    Counting() = default;
    template <class U> Counting(const Counting<U>&) {}
    T* allocate(std::size_t n) {
        live += static_cast<long>(n * sizeof(T));
        return std::allocator<T>{}.allocate(n);
    }
    void deallocate(T* p, std::size_t n) {
        live -= static_cast<long>(n * sizeof(T));
        std::allocator<T>{}.deallocate(p, n);
    }
    bool operator==(const Counting&) const { return true; }
};

static void allocated() {
    {
        std::unordered_map<int, std::string, std::hash<int>, std::equal_to<int>, Counting<std::pair<const int, std::string>>>
            m;
        std::unordered_multiset<int, std::hash<int>, std::equal_to<int>, Counting<int>> s;
        for (int i = 0; i < 5000; ++i) m[i] = "v", s.insert(i % 100), s.insert(i);
        CHECK(live > 0 && m.size() == 5000 && s.size() == 10000 && s.count(5) == 51);
        for (int i = 0; i < 5000; i += 2) m.erase(i), s.erase(i);
        auto other = m;
        CHECK(other.size() == 2500);
        other = std::move(m);
        buckets(other);
        buckets(s);
    }
    CHECK(live == 0);
}

static int budget = -1;
struct Fragile {
    int v;
    Fragile(int x) : v(x) {}
    Fragile(const Fragile& o) : v(o.v) {
        if (budget >= 0 && budget-- == 0) throw 1;
    }
    bool operator==(const Fragile& o) const { return v == o.v; }
};
struct FragileHash {
    std::size_t operator()(const Fragile& f) const { return static_cast<std::size_t>(f.v); }
};

// A throwing copy leaves the container as it was.
static void throwing() {
    std::unordered_set<Fragile, FragileHash> s;
    for (int i = 0; i < 100; ++i) s.insert(Fragile(i));
    for (int i = 100; i < 140; ++i) {
        const Fragile f(i);
        budget = 0;
        try {
            s.insert(f);
            CHECK(false);
        } catch (int) {
        }
        budget = -1;
        CHECK(s.size() == 100 && !s.contains(f));
    }
    buckets(s);
}

int main() {
    churn<std::hash<u64>>(1, 8, 20000, [](u64 i) { return i; });
    churn<std::hash<u64>>(2, 3000, 100000, [](u64 i) { return i; });
    churn<std::hash<u64>>(3, 3000, 50000, [](u64 i) { return i << 20; });
    churn<std::hash<u64>>(4, 100000, 200000, [](u64 i) { return i * 0x9e3779b97f4a7c15ull; });
    churn<Constant>(5, 100, 20000, [](u64 i) { return i; });
    churn<Three>(6, 300, 30000, [](u64 i) { return i; });
    churn<std::hash<std::string>>(7, 2000, 40000, [](u64 i) { return std::to_string(i * 7919); });
    multi<std::hash<u64>>(8, 5, 5000);
    multi<std::hash<u64>>(9, 200, 30000);
    multi<std::hash<u64>>(10, 5000, 60000);
    multi<Three>(11, 40, 10000);
    strings();
    stable();
    nodes();
    allocated();
    throwing();
    std::puts("ok");
}
