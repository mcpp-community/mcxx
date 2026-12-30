// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

// Object-oriented and error-handling kernels: virtual calls over a heterogeneous list, and exceptions through a few
// frames. Usage: objects dispatch|except N. Each prints a checksum.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <stdexcept>
#include <string_view>
#include <vector>

using u64 = std::uint64_t;

struct Shape {
    virtual ~Shape() = default;
    virtual u64 area() const = 0;
    virtual void grow(u64 by) = 0;
};
struct Square final : Shape {
    u64 side;
    explicit Square(u64 s) : side(s) {}
    u64 area() const override { return side * side; }
    void grow(u64 by) override { side = (side + by) % 1000; }
};
struct Rect final : Shape {
    u64 w, h;
    Rect(u64 w_, u64 h_) : w(w_), h(h_) {}
    u64 area() const override { return w * h; }
    void grow(u64 by) override { w = (w + by) % 997; }
};
struct Circle final : Shape {
    u64 r;
    explicit Circle(u64 r_) : r(r_) {}
    u64 area() const override { return 355 * r * r / 113; }
    void grow(u64 by) override { r = (r + by) % 991; }
};
struct Triangle final : Shape {
    u64 b, h;
    Triangle(u64 b_, u64 h_) : b(b_), h(h_) {}
    u64 area() const override { return b * h / 2; }
    void grow(u64 by) override { h = (h + by) % 983; }
};

static u64 dispatch(u64 rounds) {
    std::vector<std::unique_ptr<Shape>> shapes;
    u64 s = 9;
    for (u64 i = 0; i < 100000; ++i) {
        s = s * 6364136223846793005ull + 1442695040888963407ull;
        u64 a = (s >> 40) % 100, b = (s >> 20) % 100;
        switch (s >> 62) {
        case 0: shapes.push_back(std::make_unique<Square>(a)); break;
        case 1: shapes.push_back(std::make_unique<Rect>(a, b)); break;
        case 2: shapes.push_back(std::make_unique<Circle>(a)); break;
        default: shapes.push_back(std::make_unique<Triangle>(a, b)); break;
        }
    }
    u64 total = 0;
    for (u64 r = 0; r < rounds; ++r)
        for (const auto& shape : shapes) total += shape->area(), shape->grow(r);
    return total;
}

[[gnu::noinline]] static u64 leaf(u64 i) {
    if (i % 100 == 0) throw std::runtime_error("boundary");
    return i;
}
[[gnu::noinline]] static u64 middle(u64 i) {
    std::vector<u64> scratch{i, i + 1, i + 2};
    return leaf(scratch[0]) + scratch[2];
}

static u64 except(u64 n) {
    u64 total = 0;
    for (u64 i = 0; i < n; ++i) {
        try {
            total += middle(i);
        } catch (const std::exception& e) {
            total += std::string_view(e.what()).size();
        }
    }
    return total;
}

int main(int argc, char** argv) {
    if (argc != 3) return 2;
    const std::string_view what = argv[1];
    const u64 n = std::strtoull(argv[2], nullptr, 10);
    u64 result;
    if (what == "dispatch") result = dispatch(n);
    else if (what == "except") result = except(n);
    else return 2;
    std::printf("%llu\n", static_cast<unsigned long long>(result));
}
