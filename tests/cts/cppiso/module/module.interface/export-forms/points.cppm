// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

export module points;
export {
struct Point { int x, y; };
int norm1(Point p) { return (p.x < 0 ? -p.x : p.x) + (p.y < 0 ? -p.y : p.y); }
}
namespace util {
export enum class Color { Red, Green };
export using Index = int;
int hidden() { return 1; }
export int visible() { return hidden() + 1; }
}
export template <class T> concept Small = sizeof(T) <= 4;
export template <Small T> int kind(T) { return 1; }
export template <class T> struct Box {
    T v;
    Box(T value) : v(value) {}
};
template <> struct Box<bool> {
    int v;
    Box(bool b) : v(b ? 10 : 20) {}
};
export Point operator+(Point a, Point b) { return {a.x + b.x, a.y + b.y}; }
