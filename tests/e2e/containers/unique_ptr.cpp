// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

// std::unique_ptr deletes what it owns once, in order, and never with a null pointer. Prints "ok".
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#define CHECK(x)                                                \
    do {                                                        \
        if (!(x)) {                                             \
            std::printf("failed at line %d\n", __LINE__);       \
            std::exit(1);                                       \
        }                                                       \
    } while (false)

static std::string trace;

// A type that owns itself: destroying it recurses through unique_ptr.
struct Tree {
    std::unique_ptr<Tree> l, r;
    char name;
    explicit Tree(char n) : name(n) {}
    ~Tree() { trace += name; }
};

static std::unique_ptr<Tree> tree(int depth, char name) {
    auto t = std::make_unique<Tree>(name);
    if (depth) t->l = tree(depth - 1, name + 1), t->r = tree(depth - 1, name + 2);
    return t;
}

struct Link {
    std::unique_ptr<Link> next;
    static inline int alive = 0;
    Link() { ++alive; }
    ~Link() { --alive; }
};

struct Shape {
    virtual ~Shape() { trace += 's'; }
};
struct Square : Shape {
    std::string label = std::string(40, 'x');
    ~Square() override { trace += 'q'; }
};

struct Counted {
    int value;
};
static std::vector<int> closed;
static std::unique_ptr<Counted>* watched;
static int seen_while_deleting;

template <> struct std::default_delete<Counted> {
    void operator()(Counted* c) const {
        closed.push_back(c->value);
        if (watched) seen_while_deleting = *watched ? (*watched)->value : -1;
        delete c;
    }
};

struct Closer {
    int* count;
    void operator()(int* p) const {
        CHECK(p != nullptr);
        ++*count;
        delete p;
    }
};

static void recursive() {
    trace.clear();
    { auto t = tree(2, 'a'); }
    // The destructor body runs first, then the members in reverse order of declaration.
    CHECK(trace == "acedbdc");

    trace.clear();
    auto t = tree(1, 'a');
    t->l = tree(0, 'x');
    CHECK(trace == "b");
    t->l = std::move(t->r);
    CHECK(trace == "bx");
    t->l = std::move(t->l);
    CHECK(trace == "bx" && t->l && t->l->name == 'c' && !t->r);
    t->l.reset();
    t->r.reset();
    CHECK(trace == "bxc");
    t = nullptr;
    CHECK(trace == "bxca");

    {
        std::unique_ptr<Link> head;
        for (int i = 0; i < 2000; ++i) {
            auto n = std::make_unique<Link>();
            n->next = std::move(head);
            head = std::move(n);
        }
        CHECK(Link::alive == 2000);
        head = std::move(head->next);
        CHECK(Link::alive == 1999);
    }
    CHECK(Link::alive == 0);
}

static void through_a_base() {
    trace.clear();
    {
        std::unique_ptr<Shape> s = std::make_unique<Square>();
        s = std::make_unique<Shape>();
        CHECK(trace == "qs");
    }
    CHECK(trace == "qss");
}

static void specialized() {
    closed.clear();
    {
        auto a = std::unique_ptr<Counted>(new Counted{1});
        auto b = std::unique_ptr<Counted>(new Counted{2});
        std::unique_ptr<Counted> none;
        watched = &a;
        seen_while_deleting = 0;
        a.reset(new Counted{3});
        // The new value is in place when the old one is deleted.
        CHECK(seen_while_deleting == 3 && closed == std::vector<int>({1}));
        a = std::move(b);
        CHECK(seen_while_deleting == 2 && closed == std::vector<int>({1, 3}));
        watched = nullptr;
        none.reset();
        none = std::move(b);
        CHECK(closed.size() == 2);
    }
    CHECK(closed == std::vector<int>({1, 3, 2}));
}

static void custom_and_arrays() {
    int count = 0;
    {
        std::unique_ptr<int, Closer> a(new int(1), Closer{&count});
        std::unique_ptr<int, Closer> b(nullptr, Closer{&count});
        b = std::move(a);
        b.reset();
        b.reset();
    }
    CHECK(count == 1);
    trace.clear();
    {
        auto many = std::make_unique<Shape[]>(3);
        std::unique_ptr<Shape[]> none;
        none = std::move(many);
        none.reset();
    }
    CHECK(trace == "sss");
}

int main() {
    recursive();
    through_a_base();
    specialized();
    custom_and_arrays();
    std::puts("ok");
}
