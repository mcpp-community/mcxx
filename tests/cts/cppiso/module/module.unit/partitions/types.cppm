// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

export module shape:types;
export namespace shapes {
struct Shape {
    virtual double area() const = 0;
    virtual ~Shape() = default;
    static int count;
};
}
