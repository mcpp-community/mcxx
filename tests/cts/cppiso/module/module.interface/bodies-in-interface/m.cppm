// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

module;
#include <cstdio>
export module m;

export struct Shape {
    Shape() : id(7) {}
    virtual ~Shape() {}
    virtual int sides() const { return 0; }
    int tag() const;
    static int twice(int v) { return 2 * v; }
    auto plus(int v) const { return id + v; }
    constexpr int seven() const { return 7; }
    friend int peek(const Shape& s) { return s.id; }
    int operator()(int v) const { return v - 1; }

  private:
    int id;
};

int Shape::tag() const { return id * 3; }

export struct Square : Shape {
    int sides() const override { return 4; }
};

export template <class T> struct Box {
    T v;
    T get() const;
    T half() const { return v / 2; }
};
template <class T> T Box<T>::get() const { return v; }

export template <class T> int kind() { return 1; }
template <> int kind<char>() { return 2; }

export inline int dflt(int v = 5) { return v; }
export auto make() { return Square{}; }

#define OPEN {
export int from_macro() OPEN return 11; }

export int chosen() {
#ifdef NOTHING
    return 0;
#else
    return 13;
#endif
}

export void report(int v)
// the body follows its comment
try {
    std::printf("%d ", v);
} catch (...) {
}

export int hidden();
