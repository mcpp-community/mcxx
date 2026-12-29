// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

export module m;
export namespace IR { struct Inst { int id; }; }
namespace B {
using namespace IR;
export template <class T> struct Base { bool positive(Inst* v) const { return v->id > 0; } };
}
export using B::Base;
