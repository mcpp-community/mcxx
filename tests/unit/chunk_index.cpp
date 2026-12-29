// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

// The index of the unordered containers on its own.
import std;
import mcpplibs.mtest;
import ftlc.opt.chunk_index;

using namespace mcpplibs::mtest;

namespace {

// As the table lays a node out: the links, the code, then the key.
struct Node {
    Node* next;
    unsigned long long back, code;
    long key;
};

UTest found{"nodes are found through the index, also past a full chunk, and not after their removal", [] {
    constexpr unsigned long buckets = 16;  // 4 chunks of 7 slots
    constexpr int shift = 60;
    constexpr unsigned long long mask = buckets / 4 - 1;
    const auto code = [](long k) { return static_cast<unsigned long long>(k) * __ftl_code_mul; };
    std::array<Node, 24> nodes;
    __ftl_uchunk* chunks = __ftl_chunks(buckets / 4, nullptr, nullptr);
    for (std::size_t i = 0; i < nodes.size(); ++i) {
        nodes[i] = {i + 1 < nodes.size() ? &nodes[i + 1] : nullptr, 0, code(long(i)), long(i)};
        __ftl_index_add(chunks, mask, nodes[i].code >> (shift + 2), __ftl_utag(nodes[i].code), &nodes[i]);
    }
    const auto find = [&](long k) {
        return __ftl_table_find<long, true, __builtin_offsetof(Node, key)>(chunks, buckets, shift, &nodes[0], code(k), k);
    };
    for (long k = 0; k < long(nodes.size()); ++k) expect(find(k) == &nodes[std::size_t(k)]) << k;
    expect(find(100) == nullptr);
    __ftl_index_remove(chunks, mask, nodes[7].code >> (shift + 2), &nodes[7]);
    expect(find(7) == nullptr);
    expect(find(8) == &nodes[8]);
    __ftl_chunks_free(chunks);
}};

}  // namespace
