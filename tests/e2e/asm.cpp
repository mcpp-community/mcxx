// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

// A function pointer handed to assembly that calls or jumps through it, or to the kernel as a signal handler, is a code
// address there, although FTLC's function pointers are ids everywhere else. A pointer handed back can be called, too.
import std;
import mcpplibs.mtest;
import mcpplibs.mtest.e2e;

using namespace mcpplibs::mtest;
using namespace std::chrono_literals;
namespace fs = std::filesystem;

namespace {

constexpr std::string_view assembly = R"(	.text
	.globl	apply
apply:                          # long apply(long (*f)(long), long v)
	movq	%rdi, %rax
	movq	%rsi, %rdi
	jmp	*%rax
	.globl	apply_twice
apply_twice:                    # long apply_twice(long (*f)(long), long v)
	pushq	%rbx
	movq	%rdi, %rbx
	movq	%rsi, %rdi
	call	*%rbx
	movq	%rax, %rdi
	call	*%rbx
	popq	%rbx
	ret
	.globl	store_with
store_with:                     # void store_with(void (*f)(int*, int), int* p, int v)
	movq	%rdi, %rax
	movq	%rsi, %rdi
	movq	%rdx, %rsi
	jmp	*%rax
	.globl	is_null
is_null:                        # long is_null(void (*f)())
	xorl	%eax, %eax
	testq	%rdi, %rdi
	sete	%al
	ret
	.globl	same
same:                           # long (*same(long (*f)(long)))(long)
	movq	%rdi, %rax
	ret
)";

constexpr std::string_view source = R"(#include <cstdio>
using Step = long (*)(long);
extern "C" long apply(Step f, long v);
extern "C" long apply_twice(Step f, long v);
extern "C" void store_with(void (*f)(int*, int), int* p, int v);
extern "C" long is_null(void (*f)());
extern "C" Step same(Step f);

static long add_one(long v) { return v + 1; }
template <int N> long add(long v) { return v + N; }  // this instance is used by the assembly only
struct S { static long tenfold(long v) { return v * 10; } };
static void store(int* p, int v) { *p = v; }

int main(int argc, char**) {
    int stored = 0;
    store_with(store, &stored, 7);
    Step chosen = argc > 1 ? add<2> : add_one;
    std::printf("%ld %ld %ld %ld %d\n", apply(add_one, 4), apply(add<100>, 1), apply(S::tenfold, 3),
                apply([](long v) { return v - 1; }, 9), stored);
    std::printf("%ld %ld\n", is_null(nullptr), is_null([] {}));
    std::printf("%ld %ld %ld\n", apply_twice(chosen, 40), same(chosen)(10), chosen(1));
}
)";

constexpr std::string_view expected = "5 101 30 8 7\n1 0\n42 11 2\n";

// A handler installed by the system call itself, as `openkal` does it: the handler and the return from it reach the
// kernel as data pointers.
constexpr std::string_view signals = R"(#include <cstdio>
asm(".text\n.globl sig_return\nsig_return:\n movl $15, %eax\n syscall\n");
extern "C" void sig_return();
struct Action { void* handler; unsigned long flags; void* restorer; unsigned long mask; };
static volatile int seen = 0;
static void handler(int number) { seen = number; }
struct Source { operator auto() const { return &handler; } };
static long call(long n, long a, long b, long c, long d) {
    long r;
    register long r10 asm("r10") = d;
    asm volatile("syscall" : "=a"(r) : "0"(n), "D"(a), "S"(b), "d"(c), "r"(r10) : "rcx", "r11", "memory");
    return r;
}
int main() {
    Action act{reinterpret_cast<void*>(&handler), 0x04000000, reinterpret_cast<void*>(&sig_return), 0}, old{};
    const long installed = call(13, 10, long(&act), 0, 8);
    call(62, call(39, 0, 0, 0, 0), 10, 0, 0);
    std::printf("%ld %d\n", installed, seen);
    call(13, 10, 0, long(&old), 8);
    const auto back = reinterpret_cast<void (*)(int)>(old.handler);
    back(7);
    std::printf("%d %d %d\n", seen, back == &handler, old.handler == act.handler);
    void (*converted)(int) = Source{};
    converted(3);
    std::printf("%d\n", seen);
}
)";

void write(const fs::path& path, std::string_view text) { std::ofstream(path, std::ios::binary) << text; }

struct Tree {
    fs::path dir;

    explicit Tree(std::string_view name) : dir(temp_dir() / name) {
        fs::create_directories(dir);
        write(dir / "calls.s", assembly);
        write(dir / "main.cpp", source);
    }

    e2e::outcome run(std::vector<std::string> argv) const {
        return e2e::run({.argv = std::move(argv), .cwd = dir, .env = {{"FTLC_NOCACHE", "1"}}, .timeout = 120s});
    }

    void ftlc(std::vector<std::string> arguments) const {
        arguments.insert(arguments.begin(), e2e::program("mcxx"));
        const auto r = run(std::move(arguments));
        expect(fatal(e2e::succeeded(r))) << r.err;
    }
};

}  // namespace

E2E function_pointers{"function pointers given to assembly", [] {
#if defined(__x86_64__)
    "compiled and linked at once"_test = [] {
        const Tree tree("asm-pointers");
        tree.ftlc({"-std=c++23", "main.cpp", "calls.s", "-o", "app"});
        expect(eq(tree.run({(tree.dir / "app").string()}).out, std::string(expected)));
    };
    "compiled apart, then linked without optimization"_test = [] {
        const Tree tree("asm-pointers-apart");
        tree.ftlc({"-std=c++23", "-O0", "-c", "main.cpp", "-o", "main.o"});
        tree.ftlc({"-O0", "-c", "calls.s", "-o", "calls.o"});
        tree.ftlc({"-O0", "main.o", "calls.o", "-o", "app"});
        expect(eq(tree.run({(tree.dir / "app").string()}).out, std::string(expected)));
    };
    "a signal handler installed by a system call"_test = [] {
        const Tree tree("kernel-pointers");
        write(tree.dir / "signals.cpp", signals);
        for (const char* level : {"-O0", "-O2"}) {
            tree.ftlc({"-std=c++23", level, "signals.cpp", "-o", "app"});
            expect(eq(tree.run({(tree.dir / "app").string()}).out, std::string("0 10\n7 1 1\n3\n")));
        }
    };
#endif
}};
