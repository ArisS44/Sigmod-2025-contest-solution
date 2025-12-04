// Unchained.hpp

#pragma once

#include <vector>
#include <cstdint>
#include <nmmintrin.h> // for crc32

// Entry stored in unchained hashtable
struct HashTuple {
    uint64_t hash;      // 64 bit hash of key
    int32_t key;        // join key
    uint32_t row_id;    // row index in the build-side hashtable
};

class UnchainedHashtable {
public:

    UnchainedHashtable();
    ~UnchainedHashtable();

    // Build the hashtable from build side tuples
    void build(const std::vector<HashTuple>& build_tuples);

    // probe: search for key, return matching row ids from build side
    std::vector<uint32_t> probe(int32_t key);

private:
    // directory: array of 64-bit entries [pointer(upper 48)| bloom(lower 16)]
    uint64_t* directory;
    size_t directory_size; // number of slots (power of 2)

    // Adjacency array: contiguous buffer of all build tuples
    HashTuple* tuples;
    size_t tuple_count;

    uint32_t shift; // shift for finding slot index (slot = hash >> shift)

    // Bloom filter tag table (global, precomputed according to paper)
    static uint16_t tags[2048];
    static bool tags_initialized;

    // Internal paper-based functions
    void lookup(int32_t key, uint64_t hash, std::vector<uint32_t>& out);
    void produce_matches(int32_t key, size_t slot, uint64_t entry, std::vector<uint32_t>& out);

    // Helper functions
    uint64_t hash32(int32_t key, uint32_t seed = 0);
    uint16_t compute_tag(uint64_t hash);
    bool could_contain(uint16_t entry_bloom, uint64_t hash);
    size_t next_pow_2(size_t n);
    static void initialize_tag_table();
};