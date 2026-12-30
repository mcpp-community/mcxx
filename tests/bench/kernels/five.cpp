// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

// Five kernels: floating point, allocation, a hash map of short strings, sorting and a memory sweep.
// Usage: five NAME N. Each prints a checksum, the same from every compiler and library.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

using u64 = std::uint64_t;

struct Lcg {
    u64 s;
    u64 next() {
        s = s * 6364136223846793005ull + 1442695040888963407ull;
        return s >> 33;
    }
};

struct Body {
    double x, y, z, vx, vy, vz, mass;
};

constexpr double pi = 3.141592653589793, solar_mass = 4 * pi * pi, days = 365.24;

static std::vector<Body> system_of_bodies() {
    std::vector<Body> b{
        {0, 0, 0, 0, 0, 0, solar_mass},
        {4.84143144246472090230e+00, -1.16032004402742838500e+00, -1.03622044471123090180e-01,
         1.66007664274403694200e-03 * days, 7.69901118419740425300e-03 * days, -6.90460016972063023100e-05 * days,
         9.54791938424326609000e-04 * solar_mass},
        {8.34336671824457987000e+00, 4.12479856412430479200e+00, -4.03523417114321381700e-01,
         -2.76742510726862411200e-03 * days, 4.99852801234917200700e-03 * days, 2.30417297573763929100e-05 * days,
         2.85885980666130812000e-04 * solar_mass},
        {1.28943695621391310100e+01, -1.51111514016986304700e+01, -2.23307578892655733700e-01,
         2.96460137564761618000e-03 * days, 2.37847173959480950900e-03 * days, -2.96589568540237561700e-05 * days,
         4.36624404335156298000e-05 * solar_mass},
        {1.53796971148509165100e+01, -2.59193146099879641000e+01, 1.79258772950371181300e-01,
         2.68067772490389322300e-03 * days, 1.62824170038242295300e-03 * days, -9.51592254519715870400e-05 * days,
         5.15138902046611451300e-05 * solar_mass},
    };
    double px = 0, py = 0, pz = 0;
    for (const Body& o : b) px += o.vx * o.mass, py += o.vy * o.mass, pz += o.vz * o.mass;
    b[0].vx = -px / solar_mass, b[0].vy = -py / solar_mass, b[0].vz = -pz / solar_mass;
    return b;
}

static void advance(std::vector<Body>& b, double dt) {
    const std::size_t n = b.size();
    for (std::size_t i = 0; i < n; ++i)
        for (std::size_t j = i + 1; j < n; ++j) {
            double dx = b[i].x - b[j].x, dy = b[i].y - b[j].y, dz = b[i].z - b[j].z;
            double d2 = dx * dx + dy * dy + dz * dz;
            double mag = dt / (d2 * std::sqrt(d2));
            double mi = b[i].mass, mj = b[j].mass;
            b[i].vx -= dx * mj * mag, b[i].vy -= dy * mj * mag, b[i].vz -= dz * mj * mag;
            b[j].vx += dx * mi * mag, b[j].vy += dy * mi * mag, b[j].vz += dz * mi * mag;
        }
    for (Body& o : b) o.x += dt * o.vx, o.y += dt * o.vy, o.z += dt * o.vz;
}

static double energy(const std::vector<Body>& b) {
    double e = 0;
    for (std::size_t i = 0; i < b.size(); ++i) {
        e += 0.5 * b[i].mass * (b[i].vx * b[i].vx + b[i].vy * b[i].vy + b[i].vz * b[i].vz);
        for (std::size_t j = i + 1; j < b.size(); ++j) {
            double dx = b[i].x - b[j].x, dy = b[i].y - b[j].y, dz = b[i].z - b[j].z;
            e -= (b[i].mass * b[j].mass) / std::sqrt(dx * dx + dy * dy + dz * dz);
        }
    }
    return e;
}

static std::string nbody(u64 steps) {
    std::vector<Body> b = system_of_bodies();
    for (u64 i = 0; i < steps; ++i) advance(b, 0.01);
    return std::to_string(static_cast<long long>(energy(b) * 1e9));
}

struct Node {
    std::unique_ptr<Node> l, r;
};

static std::unique_ptr<Node> make(u64 depth) {
    auto n = std::make_unique<Node>();
    if (depth) n->l = make(depth - 1), n->r = make(depth - 1);
    return n;
}

static u64 count(const Node& n) { return n.l ? 1 + count(*n.l) + count(*n.r) : 1; }

static std::string trees(u64 max_depth) {
    u64 total = 0;
    for (u64 d = 4; d <= max_depth; d += 2) {
        u64 iterations = u64{1} << (max_depth - d + 4);
        for (u64 i = 0; i < iterations; ++i) total += count(*make(d));
    }
    return std::to_string(total);
}

static std::vector<std::string> vocabulary(u64 n) {
    static constexpr std::string_view syllables[] = {"ka", "to", "mi", "ren", "su", "lo", "ve", "da",
                                                     "shi", "no", "pa", "qu", "ex", "or", "ul", "ben"};
    std::vector<std::string> words;
    words.reserve(n);
    for (u64 i = 0; i < n; ++i) {
        std::string w;
        for (u64 k = i;; k /= 16) {
            w += syllables[k % 16];
            if (k < 16) break;
        }
        words.push_back(std::move(w));
    }
    return words;
}

static std::string words(u64 n) {
    const std::vector<std::string> vocab = vocabulary(50000);
    Lcg rng{42};
    std::unordered_map<std::string, u64> seen;
    for (u64 i = 0; i < n; ++i) {
        u64 a = rng.next() % vocab.size(), b = rng.next() % vocab.size();
        ++seen[vocab[std::min(a, b)]];
    }
    std::vector<std::pair<std::string, u64>> ranked(seen.begin(), seen.end());
    std::sort(ranked.begin(), ranked.end(), [](const auto& x, const auto& y) {
        return x.second != y.second ? x.second > y.second : x.first < y.first;
    });
    std::string out = std::to_string(ranked.size());
    for (std::size_t i = 0; i < 3 && i < ranked.size(); ++i)
        out += " " + ranked[i].first + "=" + std::to_string(ranked[i].second);
    return out;
}

static std::string sorting(u64 n) {
    std::vector<u64> v;
    v.reserve(n);
    Lcg rng{7};
    for (u64 i = 0; i < n; ++i) v.push_back(rng.next());
    std::sort(v.begin(), v.end());
    u64 h = 0;
    for (u64 i = 0; i < n; i += 1000) h = h * 31 + v[i];
    return std::to_string(h);
}

static std::string sieve(u64 n) {
    std::vector<std::uint8_t> composite(n + 1, 0);
    u64 primes = 0;
    for (u64 i = 2; i <= n; ++i) {
        if (composite[i]) continue;
        ++primes;
        for (u64 j = i * i; j <= n; j += i) composite[j] = 1;
    }
    return std::to_string(primes);
}

int main(int argc, char** argv) {
    if (argc != 3) return 2;
    const std::string_view what = argv[1];
    const u64 n = std::strtoull(argv[2], nullptr, 10);
    std::string result;
    if (what == "nbody") result = nbody(n);
    else if (what == "trees") result = trees(n);
    else if (what == "words") result = words(n);
    else if (what == "sort") result = sorting(n);
    else if (what == "sieve") result = sieve(n);
    else return 2;
    std::printf("%s\n", result.c_str());
}
