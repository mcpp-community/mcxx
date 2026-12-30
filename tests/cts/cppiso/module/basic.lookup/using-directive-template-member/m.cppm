// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

export module m;
export namespace IR { struct Inst { int id; }; }
namespace B {
using namespace IR;
export template <class T> struct Base {
    static bool fn(Inst* v);
    bool body(Inst* v) const;
    Inst* result(Inst* v) const;
    struct In { bool nested(Inst* v) const; };
    template <class U> struct Deep { bool deep(Inst* v) const; };
};
template <class T> bool Base<T>::fn(Inst* v) { return v->id > 0; }
template <class T> bool Base<T>::body(Inst* v) const { Inst copy = *v; return copy.id > 0; }
template <class T> Inst* Base<T>::result(Inst* v) const { return v; }
template <class T> bool Base<T>::In::nested(Inst* v) const { return v->id > 0; }
template <class T> template <class U> bool Base<T>::Deep<U>::deep(Inst* v) const { return v->id > 0; }
}
export using B::Base;
