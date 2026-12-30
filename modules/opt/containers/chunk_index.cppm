// Apache License 2.0 with LLVM exceptions, see ftlc/docs/apache-2.0.txt
// Copyright (c) 2026 mcpp-community

// The index of the unordered containers: chunks of one cache line, a byte of tag for each of 7 node pointers. A lookup
// compares a chunk's tags at once and reads only the nodes whose tag matches. An element whose home chunk is full goes
// on along the probe sequence, and every chunk it passes counts it, so that a lookup stops at the first chunk that
// nothing passed. The nodes are linked in the order they were inserted: the link forward, the link back and the code
// come first in each, whatever it holds. The table that owns them is in ftlc/src/rt/prelude/unordered.hpp.
//
// A module of its own, and also a part of the library text that FTLC compiles into programs: the text takes it without
// its module lines and `export` (ftlc/src/tools/embed.h).

//@section unordered_map unordered_set
export module ftlc.opt.chunk_index;

import std.compat;

export struct __ftl_uchunk {
  unsigned long long tags;  // a byte per slot, 0 when it is empty; the last one counts the elements that passed
  void* slot[7];
};

// `count` empty chunks on cache lines. They are cleared in order here: left to first touch, a large table faults its
// pages at random during the inserts, which costs more.
export __attribute__((noinline)) inline __ftl_uchunk* __ftl_chunks(unsigned long count, void (*undo)(void*),
                                                                  void* arg) {
  void* p = malloc(count * sizeof(__ftl_uchunk) + 64);
  if (!p) {
    if (undo) undo(arg);
    throw std::bad_alloc();
  }
  __ftl_uchunk* c = (__ftl_uchunk*)(((unsigned long long)p + 64) & ~63ULL);
  ((void**)c)[-1] = p;
  return (__ftl_uchunk*)__builtin_memset(c, 0, count * sizeof(__ftl_uchunk));
}
export inline void __ftl_chunks_free(__ftl_uchunk* c) { free(((void**)c)[-1]); }

// The high bit of each zero byte of x. Exact up to the lowest: above it, a byte equal to 1 may be flagged too. In a
// search such a byte is an occupied slot, as tags have their high bit set; a search for a free slot takes the lowest.
export inline unsigned long long __ftl_zero_bytes(unsigned long long x) {
  return (x - 0x0101010101010101ULL) & ~x & 0x8080808080808080ULL;
}
export inline constexpr unsigned long long __ftl_slot_bits = 0x0080808080808080ULL;
export inline constexpr unsigned long long __ftl_code_mul = 0x9d0c6a52c20bd06fULL;
export inline unsigned char __ftl_utag(unsigned long long c) { return (unsigned char)(0x80 | (c >> 32 & 0x7f)); }

// What follows is shared by the tables, so that a program holds a few copies of it and not one for every kind of table.
// It reads a node by offset: the link forward, the link back and the code come first, whatever the node holds.
export inline void* __ftl_unext(const void* p) {
  void* v;
  __builtin_memcpy(&v, p, 8);
  return v;
}
export inline unsigned long long __ftl_uword(const void* p, long at) {
  unsigned long long v;
  __builtin_memcpy(&v, (const char*)p + at, 8);
  return v;
}

// `at` is the home chunk and `mask` the number of chunks less one.
export __attribute__((noinline)) inline void __ftl_index_add(__ftl_uchunk* b, unsigned long long mask,
                                                             unsigned long long at, unsigned char t, void* p) {
  for (unsigned long long step = 1;; at = (at + step++) & mask) {
    __ftl_uchunk& k = b[at];
    unsigned char* tag = (unsigned char*)&k.tags;
    if (unsigned long long m = __ftl_zero_bytes(k.tags) & __ftl_slot_bits) {
      int i = __builtin_ctzll(m) >> 3;
      tag[i] = t;
      k.slot[i] = p;
      return;
    }
    if (tag[7] != 255) tag[7]++;
  }
}
export __attribute__((noinline)) inline void __ftl_index_remove(__ftl_uchunk* b, unsigned long long mask,
                                                                unsigned long long at, const void* p) {
  for (unsigned long long step = 1;; at = (at + step++) & mask) {
    __ftl_uchunk& k = b[at];
    unsigned char* tag = (unsigned char*)&k.tags;
    for (int i = 0; i < 7; ++i)
      if (k.slot[i] == p && tag[i]) {
        tag[i] = 0;
        return;
      }
    if (tag[7] != 255) tag[7]--;
  }
}
export __attribute__((noinline)) inline void __ftl_index_replace(__ftl_uchunk* b, unsigned long long mask,
                                                                 unsigned long long at, const void* old, void* now) {
  for (unsigned long long step = 1;; at = (at + step++) & mask) {
    __ftl_uchunk& k = b[at];
    const unsigned char* tag = (const unsigned char*)&k.tags;
    for (int i = 0; i < 7; ++i)
      if (k.slot[i] == old && tag[i]) {
        k.slot[i] = now;
        return;
      }
  }
}
// The code of a node: the one it keeps, or that of an integer or pointer key at offset `off`.
export struct __ftl_code_kept {
  unsigned long long operator()(const void* p) const { return __ftl_uword(p, 16); }
};
export template <class I, long off> struct __ftl_code_of_key {
  unsigned long long operator()(const void* p) const {
    I k;
    __builtin_memcpy(&k, (const char*)p + off, sizeof(I));
    return (unsigned long)k * __ftl_code_mul;
  }
};
// Fills an empty index from the list. The home chunk of each element is fetched a few elements ahead of its turn, so
// that the misses of a large table overlap. An element with the low bit of its back link set is not held.
export template <class C>
[[gnu::noinline]] void __ftl_index_fill(__ftl_uchunk* b, unsigned long long mask, int sh, void* head, C code) {
  constexpr unsigned ahead = 16;
  void* pending[ahead];
  unsigned long long codes[ahead];
  unsigned long at = 0;
  for (void* p = head; p; p = __ftl_unext(p)) {
    if (__ftl_uword(p, 8) & 1) continue;
    unsigned long long c = code(p);
    __builtin_prefetch(b + (c >> (sh + 2)), 1);
    if (at >= ahead) {
      unsigned long long d = codes[at % ahead];
      __ftl_index_add(b, mask, d >> (sh + 2), __ftl_utag(d), pending[at % ahead]);
    }
    pending[at % ahead] = p;
    codes[at % ahead] = c;
    ++at;
  }
  for (unsigned long i = at > ahead ? at - ahead : 0; i < at; ++i) {
    unsigned long long d = codes[i % ahead];
    __ftl_index_add(b, mask, d >> (sh + 2), __ftl_utag(d), pending[i % ahead]);
  }
}
// The node of code c whose key, at offset `off`, equals k. `coded` nodes keep their codes, which are compared first.
export template <class K, bool coded, long off>
void* __ftl_table_find(const __ftl_uchunk* b, unsigned long nb, int sh, void* head, unsigned long long c, const K& k) {
  auto is = [&](const void* p) {
    if constexpr (coded) return __ftl_uword(p, 16) == c && *(const K*)((const char*)p + off) == k;
    else return *(const K*)((const char*)p + off) == k;
  };
  if (nb == 2) {
    for (void* p = head; p; p = __ftl_unext(p))
      if (is(p)) return p;
    return nullptr;
  }
  unsigned long long want = 0x0101010101010101ULL * __ftl_utag(c);
  unsigned long long mask = (nb >> 2) - 1, at = c >> (sh + 2);
  for (unsigned long long step = 1; step <= mask + 1; at = (at + step++) & mask) {
    const __ftl_uchunk& n = b[at];
    for (unsigned long long m = __ftl_zero_bytes(n.tags ^ want) & __ftl_slot_bits; m; m &= m - 1) {
      void* p = n.slot[__builtin_ctzll(m) >> 3];
      if (is(p)) return p;
    }
    if (!(n.tags >> 56)) break;
  }
  return nullptr;
}
