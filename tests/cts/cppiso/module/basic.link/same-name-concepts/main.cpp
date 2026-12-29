// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

import a;
import b;
template <class T> concept Pick = sizeof(T) == 2;
int main() { return fa(char{}) + fb(int{}) + int(Pick<short>) - 12; }
