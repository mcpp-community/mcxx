// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

// Acceleration of builds. Each measure only makes a build faster: FTLC_ACCEL=off turns all of them off, and the
// program built is the same with it or without.
//
// Deferred checks (-fdefer-check): ftlc -c preprocesses the unit and writes its dependencies, its unit record and,
// for an interface, the compiled interface, and leaves the check to the link. The link checks each such unit by
// itself, with the interfaces it imports, as -c would have, several at once and beside its own work, and keeps what
// passed in the cache directory, so that a unit is checked again only when something its check reads has changed.
// Units that import much the same are checked by processes that share the parsing of it (SharedCheck). With
// -fdefer-check=fast a unit is only checked as part of the program, which is faster and misses what another unit
// happens to supply, such as a declaration whose #include the unit lacks or a class only another unit defines.

export module ftlc.driver:accel.defer;

import std.compat;
import ftlc.base;
import ftlc.sys;
import :cache;   // the cache directory, fork_child
import :driver;  // exit_status

export extern "C++" {

namespace Ftl::Accel {

// How a unit record says its unit is to be checked (Unit::unchecked).
inline constexpr u8 check_at_compile = 0, check_at_link = 1, check_at_link_fast = 2;

inline bool off() {
    const char* v = std::getenv("FTLC_ACCEL");
    return v && std::strcmp(v, "off") == 0;
}

// The link may have to check units, each in a child process.
#if defined(__wasi__) || defined(__ftl_windows__) || defined(_WIN32)
constexpr bool can_defer = false;
#else
constexpr bool can_defer = true;
#endif

// fn(0) ... fn(n - 1), each in a process of its own, `jobs()` at a time, asked before each starts: whether each
// returned success. All are run, so that what is reported does not depend on their timing.
Vec<u8> fork_each_while(usize n, auto&& jobs, auto&& fn) {
    Vec<u8> passed(n);
#if defined(__wasi__) || defined(__ftl_windows__) || defined(_WIN32)
    static_cast<void>(jobs);
    for (usize k = 0; k < n; ++k) passed[k] = fn(k) == 0;
#else
    UnorderedMap<pid_t, usize> running;
    for (usize next = 0; next < n || !running.empty();) {
        if (next < n && running.size() < max(usize{jobs()}, usize{1})) {
            pid_t pid = Ftl::Run::fork_child();
            if (pid == 0) std::exit(fn(next));
            running.emplace(pid, next++);
            continue;
        }
        int ws = 0;
        pid_t pid = waitpid(-1, &ws, 0);
        if (pid < 0) break;
        if (auto it = running.find(pid); it != running.end())
            passed[it->second] = Ftl::Run::exit_status(ws) == 0, running.erase(it);
    }
#endif
    return passed;
}

// The same, `jobs` at a time.
Vec<u8> fork_each(usize n, usize jobs, auto&& fn) {
    return fork_each_while(n, [=] { return jobs; }, fn);
}

// The processors the processes of shared checks may take beyond the one each was started with: each byte in the pipe
// is a free one.
inline int job_pool[2] = {-1, -1};
inline usize link_jobs = 0;  // those the link gives to the pool when it has stopped working

inline void free_jobs(usize n) {
    u8 byte = 0;
    for (; n && job_pool[1] >= 0; --n)
        if (write(job_pool[1], &byte, 1) != 1) return;
}
inline bool take_job() {
    u8 byte = 0;
    return job_pool[0] >= 0 && read(job_pool[0], &byte, 1) == 1;
}
#if !defined(__wasi__) && !defined(__ftl_windows__) && !defined(_WIN32)
// The process that took a processor from the pool, to give it back when it ends, however it does.
inline pid_t job_holder = 0;
inline void return_job() {
    if (job_holder && job_holder == getpid()) job_holder = 0, free_jobs(1);
}
#endif
inline bool open_job_pool(usize free) {
#if !defined(__wasi__) && !defined(__ftl_windows__) && !defined(_WIN32)
    if (pipe(job_pool) != 0) return false;
    if (fcntl(job_pool[0], Ftl::Sys::FSetfl, Ftl::Sys::ONonblock) != 0) return false;
    free_jobs(free);
    return true;
#else
    static_cast<void>(free);
    return false;
#endif
}

// The link running beside the checks waits here for their result before it writes its output. Until then it holds
// `link_working` open, so that the checks can tell when it has stopped needing its processors.
inline int output_gate = -1, link_working = -1;
inline void await_checks() {
#if !defined(__wasi__) && !defined(__ftl_windows__) && !defined(_WIN32)
    if (output_gate < 0) return;
    close(link_working);
    free_jobs(link_jobs);
    u8 passed = 0;
    if (read(output_gate, &passed, 1) != 1 || !passed) std::exit(1);
    close(output_gate);
    output_gate = -1;
#endif
}

// Runs `link` and `check` at once, each in a process of its own: the value of `link`, or 1 if `check` returned false.
// `check` is given a function that says whether the link is still working. Of `jobs` processors it has half, and the
// job pool gets the rest when the link no longer needs them.
// What the link writes to stderr is held back until the check has passed, and the link writes no output before that:
// after a check that fails, it is as if the link had not run.
int link_beside_check(usize jobs, auto&& link, auto&& check) {
    auto alone = [&] { return check([] { return false; }) ? link() : 1; };
#if defined(__wasi__) || defined(__ftl_windows__) || defined(_WIN32)
    return alone();
#else
    String name = Ftl::temp_root() + "/ftlc-held-XXXXXX";
    int held = mkstemp(name.data()), gate[2], busy[2];
    if (held >= 0) unlink(name.c_str());
    if (held < 0 || pipe(gate) != 0 || pipe(busy) != 0 || fcntl(busy[0], Ftl::Sys::FSetfl, Ftl::Sys::ONonblock) != 0)
        return alone();
    bool color = Ftl::diag_color();
    link_jobs = jobs - jobs / 2;
    open_job_pool(jobs / 2);
    pid_t linking = Ftl::Run::fork_child();
    if (linking == 0) {
        close(gate[1]);
        close(busy[0]);
        output_gate = gate[0];
        link_working = busy[1];
        dup2(held, 2);
        Ftl::diag_set_color(color ? Ftl::ColorMode::Always : Ftl::ColorMode::Never);
        std::exit(link());
    }
    close(busy[1]);
    pid_t checking = Ftl::Run::fork_child();
    if (checking == 0) {
        close(gate[0]);
        close(gate[1]);
        // Nothing is written to the pipe: a read fails while the link holds it and ends once it does not.
        std::exit(check([fd = busy[0]] { u8 byte = 0; return read(fd, &byte, 1) < 0; }) ? 0 : 1);
    }
    close(busy[0]);
    auto wait_for = [](pid_t pid) {
        int ws = 0;
        return Ftl::Run::exit_status(waitpid(pid, &ws, 0) < 0 ? -1 : ws);
    };
    u8 passed = wait_for(checking) == 0;
    // The read end stays open here, so this cannot raise SIGPIPE when the link has already ended.
    if (write(gate[1], &passed, 1) != 1) kill(linking, Ftl::Sys::SigKill);
    close(gate[0]);
    close(gate[1]);
    int status = wait_for(linking);
    if (passed) {
        char buffer[4096];
        ssize_t n = 0;
        for (off_t at = 0; (n = pread(held, buffer, sizeof buffer, at)) > 0; at += n)
            std::fwrite(buffer, 1, usize(n), stderr);
    }
    close(held);
    return passed ? status : 1;
#endif
}

// The order in which units checked together are parsed. An instantiation finds what was parsed before it, imported or
// not, so a unit is checked with others only where, within each module, their program has what it parses in the order
// its own would: a partition that names what another declares without importing it is noticed as -c notices it.
class SharedOrder {
public:
    static constexpr u32 none = ~u32{0};

    // By tag: the module the unit belongs to (`none`: not one), and what it imports itself.
    SharedOrder(const Vec<u32>& module, const Vec<Vec<u32>>& imports)
        : module_(module), wanted_(module.size()), next_(module.size()) {
        for (u32 u = 0; u < imports.size(); ++u)
            for (u32 imported : imports[u]) link(imported, u);
    }

    // Takes in the program of a unit's check (the tags it parses, its own last) where it agrees with those taken.
    bool admit(const Vec<u32>& parses) {
        Vec<Pair<u32, u32>> added;
        UnorderedMap<u32, u32> last;  // by module: the unit of it parsed last
        for (u32 u : parses) {
            if (module_[u] == none) continue;
            auto [it, first] = last.try_emplace(module_[u], u);
            if (first) continue;
            u32 before = std::exchange(it->second, u);
            if (linked_.contains(key(before, u))) continue;
            if (follows(before, u)) {  // one taken in has them the other way round
                for (usize k = added.size(); k--;) {
                    linked_.erase(key(added[k].first, added[k].second));
                    next_[added[k].first].pop_back();
                }
                return false;
            }
            link(before, u), added.push_back({before, u});
        }
        for (u32 u : parses) ++wanted_[u];
        return true;
    }

    // What was taken in, in such an order: what more of them parse comes first, so that the processes part late.
    Vec<u32> order() const {
        Vec<u32> before(wanted_.size()), result;
        for (u32 u = 0; u < wanted_.size(); ++u)
            if (wanted_[u])
                for (u32 v : next_[u]) ++before[v];
        std::priority_queue<Pair<u32, u32>> ready;  // wanted, then the lower tag (complemented)
        for (u32 u = 0; u < wanted_.size(); ++u)
            if (wanted_[u] && !before[u]) ready.push({wanted_[u], ~u});
        while (!ready.empty()) {
            u32 u = ~ready.top().second;
            ready.pop();
            result.push_back(u);
            for (u32 v : next_[u])
                if (!--before[v] && wanted_[v]) ready.push({wanted_[v], ~v});
        }
        for (u32 u = 0; u < wanted_.size(); ++u)  // units that import each other: their checks fail here
            if (wanted_[u] && before[u]) result.push_back(u);
        return result;
    }

private:
    static u64 key(u32 a, u32 b) { return u64(a) << 32 | b; }
    void link(u32 a, u32 b) {
        if (linked_.insert(key(a, b)).second) next_[a].push_back(b);
    }
    // Whether `a` already has to come after `b`.
    bool follows(u32 a, u32 b) const {
        Vec<u8> seen(next_.size());
        Vec<u32> todo{b};
        while (!todo.empty()) {
            u32 u = todo.back();
            todo.pop_back();
            for (u32 v : next_[u]) {
                if (v == a) return true;
                if (!std::exchange(seen[v], u8{1})) todo.push_back(v);
            }
        }
        return false;
    }

    Vec<u32> module_, wanted_;  // by tag; wanted: how many of those taken in parse it
    Vec<Vec<u32>> next_;        // by tag: what has to follow it
    UnorderedSet<u64> linked_;  // the pairs in next_
};

// Several units checked by processes that share what the units import. A process parses the units in order. Where only
// some of the units it stands for import the next one, it forks a process for those and goes on without it for the
// rest; and where one of them ends, it forks a process that ends the program there. So each unit is parsed after what
// it imports and nothing else, as the last one, as when it is checked alone, and what several import in the same
// company is parsed once for them all.
struct SharedCheck {
    Vec<Vec<u32>> needs;    // for each unit to check: the tags of the units it parses, its own last
    Vec<u32> ids;           // for each unit to check: what it is reported as
    Vec<Vec<u64>> needed;   // by place in the parse: a bit for each unit to check that parses the unit there
    Vec<Vec<u64>> ending;   // by place in the parse: a bit for the unit to check that is there
    Vec<u64> standing;      // the units this process stands for, a bit each
    int report = -1;        // where a process writes the ids of the units that passed
    const Vec<Vec<u32>>* headers = nullptr;  // by tag: the headers each unit reads

    void add(u32 id, Vec<u32> units) { ids.push_back(id), needs.push_back(std::move(units)); }

    // The tags of the units in the order they will be parsed.
    void place(const Vec<u32>& order) {
        usize words = (needs.size() + 63) / 64;
        UnorderedMap<u32, usize> at;
        for (usize k = 0; k < order.size(); ++k) at.try_emplace(order[k], k);
        needed.assign(order.size(), Vec<u64>(words));
        ending.assign(order.size(), Vec<u64>(words));
        standing.assign(words, 0);
        for (usize t = 0; t < needs.size(); ++t) {
            for (u32 tag : needs[t]) needed[at[tag]][t / 64] |= u64{1} << (t % 64);
            ending[at[needs[t].back()]][t / 64] |= u64{1} << (t % 64);
        }
        // A header's declarations are preprocessed once, in the first unit that reads it: a unit to check can stand
        // here only if each such unit for what it reads is one it parses.
        UnorderedMap<u32, usize> first;  // by header: the place of the first unit that reads it
        for (usize k = 0; k < order.size(); ++k)
            for (u32 h : (*headers)[order[k]]) first.try_emplace(h, k);
        UnorderedMap<u32, Vec<usize>> from;  // by tag: the places of those units, for the headers the unit reads
        for (u32 tag : order) {
            Vec<usize>& places = from[tag];
            for (u32 h : (*headers)[tag]) places.push_back(first[h]);
            sort(places);
            places.erase(std::unique(places.begin(), places.end()), places.end());
        }
        for (usize t = 0; t < needs.size(); ++t) {
            auto parsed = [&](usize place) { return (needed[place][t / 64] >> (t % 64) & 1) != 0; };
            if (std::ranges::all_of(needs[t], [&](u32 tag) { return std::ranges::all_of(from[tag], parsed); }))
                standing[t / 64] |= u64{1} << (t % 64);
        }
    }

    bool stands_for_any() const { return std::ranges::any_of(standing, [](u64 w) { return w != 0; }); }

    // True in a process that stands for those of `want`, false in one that stands for the rest: two of them where this
    // one stood for both kinds.
    bool part(const Vec<u64>& want) {
        bool in = false, out = false;
        for (usize w = 0; w < standing.size(); ++w)
            in |= (standing[w] & want[w]) != 0, out |= (standing[w] & ~want[w]) != 0;
        if (!in) return false;
        if (!out) return true;
#if !defined(__wasi__) && !defined(__ftl_windows__) && !defined(_WIN32)
        // With no processor free, the new process runs on this one's, which waits for it.
        bool job = take_job();
        pid_t pid = Ftl::Run::fork_child();
        if (pid < 0 && job) free_jobs(1), job = false;  // those of `want` are then checked alone
        if (pid == 0) {
            for (usize w = 0; w < standing.size(); ++w) standing[w] &= want[w];
            job_holder = job ? getpid() : 0;
            return true;
        }
        if (int ws = 0; !job && pid > 0) waitpid(pid, &ws, 0);
        for (usize w = 0; w < standing.size(); ++w) standing[w] &= ~want[w];
#endif
        return false;
    }

    static bool parse_unit(void* check, usize place) {
        SharedCheck& c = *static_cast<SharedCheck*>(check);
        return c.part(c.needed[place]);
    }
    static bool end_at_unit(void* check, usize place) {
        SharedCheck& c = *static_cast<SharedCheck*>(check);
        return c.part(c.ending[place]);
    }
};

// Runs each group in processes of its own, the first calling `check`, which parses as the group says and returns
// whether the units its process stands for passed: the ids of the units that did. A unit missing from them has to be
// checked alone, which also says what is wrong with it.
Vec<u32> check_together(Vec<SharedCheck>& groups, auto&& check) {
    Vec<u32> passed;
#if !defined(__wasi__) && !defined(__ftl_windows__) && !defined(_WIN32)
    int report[2];
    if (pipe(report) != 0) return passed;
    std::atexit(return_job);
    Vec<pid_t> waiting;  // the first process of each group not yet waited for
    for (usize k = 0; k < groups.size(); ++k) {
        SharedCheck& group = groups[k];
        group.report = report[1];
        bool job = take_job();
        pid_t pid = Ftl::Run::fork_child();
        if (pid == 0) {
            close(report[0]);
            job_holder = job ? getpid() : 0;
            bool ok = check(k, group);  // returns once in this process and once in each it forked
            for (usize t = 0; ok && t < group.ids.size(); ++t)
                if (group.standing[t / 64] >> (t % 64) & 1)
                    ok = write(group.report, &group.ids[t], sizeof(u32)) == sizeof(u32);
            return_job();
            // Those it forked: nothing is left running when the last process of a group is waited for.
            for (int ws = 0; waitpid(-1, &ws, 0) > 0;) {}
            _exit(ok ? 0 : 1);
        }
        if (pid < 0) continue;
        if (int ws = 0; !job) waitpid(pid, &ws, 0);
        else waiting.push_back(pid);
    }
    close(report[1]);
    // Every process holds the other end while it lives.
    for (u32 id = 0; read(report[0], &id, sizeof id) == sizeof id;) passed.push_back(id);
    close(report[0]);
    for (pid_t pid : waiting) {
        int ws = 0;
        waitpid(pid, &ws, 0);
    }
#else
    static_cast<void>(groups), static_cast<void>(check);
#endif
    return passed;
}

// The units that have passed their check: each one's link summary, under a hash of the compiler, the command and the
// records of the unit and of what it imports.
struct Checked {
    static constexpr StringView magic = "FTLC-K1\n";
    Ftl::BuildCache::Config cache;  // no directory: nothing is kept
    Hash128 command;

    bool load(const Hash128& key, String& summary) const {
        if (cache.dir.empty()) return false;
        String path = Ftl::BuildCache::entry_path(cache, 'k', key), data;
        StringView body;
        if (!Ftl::read_regular_file(path, data) || !Ftl::BuildCache::unseal(data, magic, body)) return false;
        Ftl::BuildCache::touch(path);
        summary = body;
        return true;
    }

    void store(const Hash128& key, StringView summary) const {
        if (cache.dir.empty()) return;
        String bytes(magic);
        bytes += summary;
        Ftl::BuildCache::seal(bytes);
        Ftl::BuildCache::mark(cache);
        if (Ftl::BuildCache::put_atomic(Ftl::BuildCache::entry_path(cache, 'k', key), bytes) && !(key.lo & 63))
            Ftl::BuildCache::evict(cache);
    }
};

// Kept unless the command (`cache_flag` 0: --cache=off) or FTLC_NOCACHE turns the cache off.
inline Checked checked_units(int cache_flag, int argc, char** argv) {
    Checked c{Ftl::BuildCache::config(cache_flag, true), {}};
    const char* no = std::getenv("FTLC_NOCACHE");
    if (cache_flag == 0 || (no && *no && std::strcmp(no, "0") != 0)) c.cache.dir.clear();
    if (c.cache.dir.empty()) return c;
    c.cache.enabled = true;  // so that the hash of this compiler is remembered
    String id = Ftl::BuildCache::build_id(c.cache);
    if (id.empty()) return c.cache.dir.clear(), c;
    Ftl::Hasher h;
    h.field("ftlc checked unit 1").field(id).field(Ftl::target_name());
    // The command without what only names files: the records hold what is compiled.
    for (int i = 1; i < argc; ++i) {
        StringView a(argv[i]);
        if (a == "-o" || a == "-j") ++i;
        else if (!a.starts_with("-o") && !a.starts_with("-j") && !a.starts_with("--cache") && !a.ends_with(".o")
                 && !a.ends_with(".a"))
            h.field(a);
    }
    c.command = h.finish();
    return c;
}

}

}
