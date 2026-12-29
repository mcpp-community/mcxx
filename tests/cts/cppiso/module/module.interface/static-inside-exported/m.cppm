// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

export module m;
export struct Counter {
    static constexpr int step = 2;
    static int twice(int x) { return x * step; }
};
export template <class T>
struct Size {
    static constexpr int value = sizeof(T);
};
export inline int next() {
    static int calls = 0;
    return ++calls;
}
export constexpr int limit = 7;
export static_assert(limit > 0);
export {
    static_assert(Counter::step == 2);
}
