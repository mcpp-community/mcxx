// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

// The resident link (FTLC_RESIDENT=1, Linux only). A link that finds a unit changed since the last link of the same
// command forks as its parser reaches that unit: the child keeps what has been parsed and listens. The next such link
// sends it the output's name, its environment and its standard streams, and a fork of it reads the program again, has
// the parser take it over from that unit (resume_parse) and finishes the link. Whatever cannot be taken over, and any error there,
// leaves the link to run as a whole, which makes a new resident process. One exits on its first failure, when another
// takes its place, or after FTLC_RESIDENT_TIMEOUT seconds (600) without a link. FTLC_RESIDENT_LOG=<file> records
// what they did.
export module ftlc.driver:accel.resident;

import std.compat;
import ftlc.base;
import ftlc.sys;
import ftlc.front;  // parse_setup

export extern "C++" {

namespace Ftl::Accel::Resident {

#if defined(__linux__)

struct State {
    String socket;  // empty: not a link a resident process takes
    u64 stamp = 0;  // of the compiler and its variables: a process made under other ones is of no use
    u64 settings = 0;  // of the units' flags, at the stop
    usize stop = 0;    // the number of units parsed before the stop
    bool resumed = false;
    // In a resident process: links the same command, writing `output`.
    int (*link)(const char* output) = nullptr;
};
inline State state;

inline bool active() { return !state.socket.empty(); }
inline bool resumed() { return state.resumed; }

inline void log(StringView what) {
    const char* path = std::getenv("FTLC_RESIDENT_LOG");
    if (!path) return;
    int fd = open(path, Sys::OWrOnly | Sys::OCreat | Sys::OAppend | Sys::OCloexec, 0600);
    if (fd < 0) return;
    String line = "resident " + std::to_string(getpid()) + ": " + String(what) + "\n";
    write_all(fd, line);
    close(fd);
}

// In a resumed link that cannot go on.
[[noreturn]] inline void give_up(const char* why) {
    log(why);
    _exit(1);
}

// The directory of the sockets and records, this user's alone; empty where there is none to be had.
inline String directory() {
    const char* run = std::getenv("XDG_RUNTIME_DIR");
    String dir = run && *run ? String(run) + "/ftlc" : temp_root() + "/ftlc-" + std::to_string(getuid());
    mkdir(dir.c_str(), 0700);
    struct stat st;
    if (lstat(dir.c_str(), &st) != 0 || !S_ISDIR(st.st_mode) || st.st_uid != getuid() || (st.st_mode & 077)) return {};
    return dir;
}

// Makes this link one a resident process takes. A link is known by its command, whatever directory its output goes
// to, and by where it runs.
inline void open_link(int argc, char** argv, int (*link)(const char* output)) {
    const char* on = std::getenv("FTLC_RESIDENT");
    if (!on || StringView(on) != "1") return;
    String dir = directory();
    struct stat exe;
    if (dir.empty() || stat("/proc/self/exe", &exe) != 0) return;
    Hasher command, stamp;
    command.field(current_dir());
    for (int i = 0; i < argc; ++i) {
        StringView a = argv[i];
        if (i && StringView(argv[i - 1]) == "-o") a = a.substr(a.rfind('/') + 1);
        command.field(a);
    }
    stamp.add_u64(u64(exe.st_size)).add_u64(u64(exe.st_mtim.tv_sec)).add_u64(u64(exe.st_mtim.tv_nsec))
        .add_u64(u64(exe.st_ino));
    // FTLC reads its own variables once. The rest of the environment comes with each link: build tools change some
    // of it from one command to the next.
    for (char** e = environ; *e; ++e)
        if (StringView v = *e; v.starts_with("FTLC_")) stamp.field(v);
    String socket = dir + "/" + command.finish().hex();
    if (socket.size() >= sizeof(sockaddr_un{}.sun_path)) return;
    state.socket = std::move(socket), state.stamp = stamp.finish().lo, state.link = link;
}

inline sockaddr_un address() {
    sockaddr_un a{};
    a.sun_family = Sys::AfUnix;
    std::memcpy(a.sun_path, state.socket.data(), state.socket.size());
    return a;
}

// Has a resident process do this link: true where it wrote `output` and said what there was to say.
inline bool ask(const char* output) {
    if (!active() || resumed()) return false;
    int s = socket(Sys::AfUnix, Sys::SockSeqpacket | Sys::SockCloexec, 0);
    if (s < 0) return false;
    sockaddr_un a = address();
    char reply = 1;
    if (connect(s, reinterpret_cast<const sockaddr*>(&a), sizeof a) == 0) {
        // The stamp, the output's name and each variable, each text ended by a zero.
        String request(reinterpret_cast<const char*>(&state.stamp), 8);
        request.append(output, std::strlen(output) + 1);
        for (char** e = environ; *e; ++e) request.append(*e, std::strlen(*e) + 1);
        const int streams[3] = {0, 1, 2};
        std::fflush(nullptr);
        if (Sys::send_descriptors(s, request.data(), request.size(), streams, 3))
            while (read(s, &reply, 1) < 0 && Sys::error() == Sys::EIntr) {}
    }
    close(s);
    return reply == 0;
}

// Runs one link for a client in a fork of this process, under the signal handling `piped` of the link for a closed pipe.
// False where this process is of no more use.
inline bool answer(int client, int listener, const struct sigaction& piped) {
    static Vec<char> request(usize{1} << 20);  // a longer one does not fit the socket
    int streams[3] = {-1, -1, -1}, n = 0;
    ssize_t size = Sys::receive_descriptors(client, request.data(), request.size(), streams, &n);
    auto close_streams = [&] {
        for (int k = 0; k < n; ++k) close(streams[k]);
    };
    if (size <= 8 || usize(size) == request.size() || n != 3 || request[usize(size) - 1])
        return close_streams(), true;
    u64 stamp;
    std::memcpy(&stamp, request.data(), 8);
    if (stamp != state.stamp) {
        log("another compiler or FTLC variable: exits");
        return close_streams(), false;  // closing the connection tells the client
    }
    char* output = request.data() + 8;
    int said = Sys::memory_file("ftlc-resident");
    pid_t pid = said < 0 ? -1 : fork();
    if (pid == 0) {
        dup2(streams[0], 0), dup2(streams[1], 1), dup2(said, 2);
        close(client), close(listener), close(said), close_streams();
        sigaction(Sys::SigPipe, &piped, nullptr);
        static Vec<char*> environment;
        for (char* e = output + std::strlen(output) + 1; e < request.data() + size; e += std::strlen(e) + 1)
            environment.push_back(e);
        environment.push_back(nullptr);
        environ = environment.data();
        state.resumed = true;
        int status = state.link(output);
        std::fflush(nullptr);
        _exit(status);
    }
    bool linked = false, left = false;
    if (pid > 0) {
        // A client that goes away takes its link with it.
        int child = int(syscall(Sys::SysPidfdOpen, pid, 0));
        if (child >= 0) {
            pollfd fds[2] = {{client, Sys::PollIn, 0}, {child, Sys::PollIn, 0}};
            int ready;
            while ((ready = poll(fds, 2, -1)) < 0 && Sys::error() == Sys::EIntr) {}
            if (ready > 0 && fds[0].revents && !fds[1].revents) left = true, kill(pid, Sys::SigKill);
            close(child);
        }
        int ws = 0;
        pid_t got;
        while ((got = waitpid(pid, &ws, 0)) < 0 && Sys::error() == Sys::EIntr) {}
        linked = got == pid && WIFEXITED(ws) && WEXITSTATUS(ws) == 0;
    }
    if (linked) {
        String text;
        lseek(said, 0, Sys::SeekSet);
        read_fd(said, text, true);
        write_all(streams[2], text);
    }
    if (said >= 0) close(said);
    close_streams();  // before the reply: whoever waits on the client's streams must see them end
    log(linked ? "linked" : left ? "the client left" : "could not link: exits");
    if (linked) {
        char done = 0;
        write(client, &done, 1);
    }
    return linked || left;
}

// Writes to `ready` once it listens.
[[noreturn]] inline void serve(int ready) {
    setsid();
    // A build tool waits for the link's streams to close: nothing the link holds stays open here.
    int null = open("/dev/null", Sys::ORdWr);
    if (null < 0) _exit(0);
    dup2(null, 0), dup2(null, 1), dup2(null, 2);
    if (ready != 3) dup2(ready, 3);
    Sys::close_from(4);
    struct sigaction ignore{}, piped{};  // a client that has gone must not take this process with it
    Sys::set_handler(ignore, Sys::SigIgn);
    sigaction(Sys::SigPipe, &ignore, &piped);
    int listener = socket(Sys::AfUnix, Sys::SockSeqpacket | Sys::SockCloexec, 0);
    sockaddr_un a = address();
    unlink(state.socket.c_str());
    struct stat own, now;
    if (listener < 0 || bind(listener, reinterpret_cast<const sockaddr*>(&a), sizeof a) != 0
        || listen(listener, 4) != 0 || lstat(state.socket.c_str(), &own) != 0)
        _exit(0);
    auto mine = [&] { return lstat(state.socket.c_str(), &now) == 0 && now.st_ino == own.st_ino; };
    const char* limit = std::getenv("FTLC_RESIDENT_TIMEOUT");
    long seconds = limit ? std::strtol(limit, nullptr, 10) : 600;
    log("stopped after " + std::to_string(state.stop) + " units, listens");
    write(3, "", 1), close(3);
    for (long idle = 0; idle < seconds && mine();) {
        pollfd p{listener, Sys::PollIn, 0};
        int ready = poll(&p, 1, 1000);
        if (ready == 0) ++idle;
        if (ready <= 0) continue;
        int client = accept4(listener, nullptr, nullptr, Sys::SockCloexec);
        if (client < 0) continue;
        bool keep = answer(client, listener, piped);
        close(client);
        if (!keep) break;
        idle = 0;
    }
    if (mine()) unlink(state.socket.c_str());
    log("exits");
    _exit(0);
}

// parse_setup.unit_done: becomes a resident process where the link gets to the unit that changed last.
inline void unit_done(usize units) {
    if (units != state.stop) return;
    parse_setup.unit_done = nullptr;
    if (diag_warnings() || diag_errors()) return;  // what was said of these units would not be said again
    std::fflush(nullptr);
    int ready[2];
    if (pipe(ready) != 0) return;
    pid_t pid = fork();
    if (pid == 0) serve(ready[1]);
    close(ready[1]);
    // The next link may come as soon as this one ends: it has to find the process listening.
    char byte;
    while (pid > 0 && read(ready[0], &byte, 1) < 0 && Sys::error() == Sys::EIntr) {}
    close(ready[0]);
}

// Before an active link's parse, with a hash of each unit's text and of their flags. Records the texts, and where one
// differs from the last link's, late enough to be worth it, has the parser stop before it.
inline void before_parse(const Vec<u64>& units, u64 settings) {
    String path = state.socket + ".units", last;
    String now(reinterpret_cast<const char*>(units.data()), units.size() * 8);
    bool had = read_regular_file(path, last);
    write_file_atomically(path, now);
    if (state.resumed) {
        if (settings != state.settings) give_up("a unit's flags changed");
        return;
    }
    if (!had) return;
    usize same = 0;
    while (same < units.size() && same * 8 + 8 <= last.size() && std::memcmp(&units[same], last.data() + same * 8, 8) == 0)
        ++same;
    // An unchanged program says nothing about where the next change will be; before an eighth, too little is saved.
    if (same == units.size() || same < max<usize>(1, units.size() / 8)) return;
    state.stop = same, state.settings = settings;
    parse_setup.unit_done = &unit_done;
}

#else

inline bool active() { return false; }
inline bool resumed() { return false; }
[[noreturn]] inline void give_up(const char*) { std::abort(); }
inline void open_link(int, char**, int (*)(const char*)) {}
inline bool ask(const char*) { return false; }
inline void before_parse(const Vec<u64>&, u64) {}

#endif

}  // namespace Ftl::Accel::Resident

}  // extern "C++"
