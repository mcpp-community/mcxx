// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

export module m;
export namespace lib {
enum class resources { low, high };
int resources(int which) { return which + 40; }
enum resources preference() { return resources::high; }
struct options {
    enum resources wanted = resources::high;
};
}
