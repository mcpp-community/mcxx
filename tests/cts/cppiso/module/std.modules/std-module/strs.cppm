// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

export module strs;
import std;
export std::string join(const std::vector<std::string>& v) {
    std::string out;
    for (const std::string& s : v) out += (out.empty() ? "" : ",") + s;
    return out;
}
