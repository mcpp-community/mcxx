// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.

export module ftlc.driver:driver;

import std.compat;
import ftlc.base;
import ftlc.lex;
import :cache;
import ftlc.sys;

export extern "C++" {

// What the driver's source files share.


const String& all_intrinsic_macros();  // lex/intrinsic_macros.cpp
int ftlc_main(int argc, char** argv);  // driver/main.cpp; ftlc.main calls it

namespace Ftl {
String experimental_host(bool color);                // driver/upgrade.cpp
namespace Vscode {
[[noreturn]] void emit(String dir);                  // driver/vscode.cpp
}
namespace Run {
int exit_status(int ws);                             // driver/run.cpp
int main(int argc, char** argv, int first, bool diff);
}
namespace Upgrade {
int help();                                          // driver/upgrade.cpp
int main(int argc, char** argv);
}
}

struct LinkFlags {
    bool strict_aliasing = true;
    bool delete_null_checks = true;
    bool wrapv = false;
    bool rounding_math = false;
    bool unsigned_char = !Ftl::arch_info.char_signed;
    bool debug = false;
    bool ssp = false, ssp_strong = false, ssp_all = false;
    bool hardened = false;
    bool common = false;
    bool frame_pointer = false;
    bool pie = false;
};

struct Options {
    const char* input = nullptr;
    Vec<const char*> inputs;
    Vec<String> lib_dirs;
    Vec<String> exports;
    Vec<Pair<usize, String>> libs;
    String dep_file, dep_target;
    String output = Ftl::target_os_windows ? "a.exe" : "a.out";
    Vec<String> include_dirs;
    Vec<String> quote_dirs, system_dirs, after_dirs;
    String predefs;
    Vec<Pair<String, String>> macro_prefix_map;
    u64 isa = 0;
    u64 max_memory = 0;
    i64 c_stdc_version = 202311;
    enum class Lang : i8 { ByExtension, C, Cxx, Asm, AsmCpp };
    Vec<Lang> input_langs;
    String facts;
    String p1689_file, p1689_target;
    String module_mapper;
    bool modules = false;
    u8 defer_check = 0;          // -fdefer-check: how the link is to check the unit (Accel::check_at_*)
    bool summary_only = false;   // check a unit by itself and write only its link summary
    Vec<String> warning_flags;   // the -W options, for units checked at link time
    Vec<String> unit_system_dirs;  // the system directories of those units
    String plugin_out;
    String profile, pgo_train;
    int opt_level = 0;
    u32 quote_count = 0;
    u32 system_from = 0;
    bool level_default = false;
    bool deps_only = false;
    Lang lang = Lang::ByExtension;
    bool cxx26 = false;
    Ftl::FixMode fix = Ftl::FixMode::Off;
    enum class Tri : i8 { Default, Off, On };
    Tri contracts_on = Tri::Default;
    u8 contracts = Ftl::ContractEnforce;
    Tri x87_long_double = Tri::Default;
    u8 pic = 0, pie = 0;
    bool reactor = false;
    bool c_before_c23 = false;
    bool gnu89_inline = false;
    bool compile_only = false;
    bool syntax_only = false;
    u8 test_crash = 0;
    bool preprocess = false;
    bool linemarkers = true;
    bool dump_macros = false;
    bool assembly = false;
    bool output_set = false;
    bool deps = false;
    bool user_deps = false;
    bool dep_phony = false;
    u8 strict_ansi = 0;
    bool emit_ir = false;
    bool time_phases = false;
    bool time_json = false;
    bool strict_std = false;
    LinkFlags link;
    bool zmm = false;
    bool plugin_trace = false;
    enum class Pgo : u8 { None, Generate, Use } pgo = Pgo::None;
};

String program_name();
[[noreturn]] __attribute__((format(printf, 1, 2))) void option_error(const char* fmt, ...);
bool is_object_path(StringView p);
bool takes_value(StringView a);
bool cache_key(const Options& opt, int argc, char** argv, const Ftl::BuildCache::Config& cfg, bool link_only,
               Ftl::Hash128& key, Ftl::Hash128& pack);

}  // extern "C++"
