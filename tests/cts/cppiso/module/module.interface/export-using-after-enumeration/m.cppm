// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

module;
typedef int I;
typedef unsigned char B;
export module m;
enum { A };
enum E : unsigned char { C };
export using ::I;
export using ::B;
export enum F { G };
using ::G;
export using ::G;
