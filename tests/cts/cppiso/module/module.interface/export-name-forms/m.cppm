// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

export module m;
export {
    struct A { int v = 1; };
    enum E { e1 = 1 };
    enum class F { f1 = 1 };
    int x = 1;
    using T = int;
    typedef int L;
    template <class U> struct V { U u = 1; };
    template <class U> U g(U u) { return u; }
    template <class U> using W = V<U>;
    template <class U> constexpr U z = U(1);
    template <class U> concept C = true;
    namespace N { int nn = 1; struct B { int v = 1; }; }
    inline namespace I { int ii = 1; }
    extern "C++" { int cc = 1; struct CS { int v = 1; }; }
    extern "C" { int ec = 1; }
    union Un { int a; };
    void fn(struct Elab*) {}
}
export struct Later;
struct Later { int q = 1; };
export extern int y;
int y = 1;
export enum class Op : int;
enum class Op : int { o = 1 };
export namespace M = N;
export namespace K { using N::nn; }
export template <class U> struct Tm;
template <class U> struct Tm { U u = 1; };
export class Cl *pc;
