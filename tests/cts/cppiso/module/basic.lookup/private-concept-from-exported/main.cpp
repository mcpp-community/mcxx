// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

import m;
template <class T> concept Priv = sizeof(T) == 4;
int main() {
    S<char> s;
    S<int> t;
    return int(Small<char>) + int(Small<int>) + f(char{}) + f(int{}) + s.get() + t.get() + g(char{}) + g(int{})
        + int(Priv<int>) - 11;
}
