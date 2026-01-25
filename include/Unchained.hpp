// Unchained.hpp

#pragma once

#include <vector>
#include <cstdint>

// Portable CRC32 intrinsics
#ifdef __ARM_FEATURE_CRC32
#include <arm_acle.h>
#else
#include <nmmintrin.h>
#endif

namespace Contest {

// Entry stored in unchained hashtable
struct HashTuple {
    uint64_t hash;      // 64 bit hash of key
    int32_t key;        // join key
    uint32_t row_id;    // row index in the build-side hashtable
};

// Forward declarations (defined in tuple_collector.hpp)
struct PartitionTuples;
struct CollectedTuples;


class UnchainedHashtable {
public:

    UnchainedHashtable();
    ~UnchainedHashtable();

    // Build the hashtable from build side tuples
    void build(std::vector<HashTuple>& build_tuples);

    // Build in parallel pipeline
    void build_parallel(const CollectedTuples& collected_tuples);

    // probe: search for key, return matching row ids from build side
    void probe(int32_t key, std::vector<uint32_t>& out);

    // now public static to hash the build_rows when collecting tuples
    static uint64_t hash32(int32_t key, uint32_t seed = 0);

private:
    // directory_raw: actual allocated array (size = directory_size+1)
    // directory: array of 64-bit entries [pointer to end of bucket(upper 48)| bloom(lower 16)]
    // directory points to directory_raw +1, enables directory[-1] usage
    uint64_t* directory_raw;
    uint64_t* directory;
    size_t directory_size; // number of slots (power of 2)

    // Adjacency array: contiguous buffer of all build tuples
    HashTuple* tuples;
    size_t tuple_count;

    uint32_t shift; // shift for finding slot index (slot = hash >> shift)

    // Bloom filter tag table (global, precomputed according to paper)
    static uint16_t tags[2048];
    static bool tags_initialized;

    // Internal probe helpers
    void lookup(int32_t key, uint64_t hash, std::vector<uint32_t>& out);
    void produce_matches(int32_t key, size_t slot, uint64_t entry, std::vector<uint32_t>& out);

    // Internal build helpers (old single threaded)
    void clear(); // delete old buffers, reset members
    void empty_directory(); // edge case, minimal empty table
    void compute_directory_params(); // directory_size, shift, allocate memory for directory and tuples
    void count_tuples_per_slot(std::vector<HashTuple>& build_tuples, std::vector<size_t>& counts); // first pass (how many tuples in each slot)
    void compute_offsets_from_counts(std::vector<size_t>& counts, std::vector<size_t>& offsets); // prefix sums per slot
    // second pass, tuples into adjacency array according to their slots (write_pos holds the current write index per slot)
    void tuples_into_adj_array(const std::vector<HashTuple>& build_tuples, const std::vector<size_t>& offsets, std::vector<size_t>& write_pos);
    void build_bloom_and_directory(const std::vector<size_t>& offsets, const std::vector<size_t>& counts); // for directory entries (pointer+bloom)

    // Internal build helpers for parallel
    void compute_directory_params_for_count(size_t total_tuples);
    void post_process_partition(size_t partition_id, const PartitionTuples& partition_tuples, size_t base_index);

    // Slot range helpers for partitions
    static size_t slots_per_partition(size_t dir_size);
    static void slot_range_for_partition(size_t partition, size_t dir_size, size_t& start, size_t& end);
    
    // Helper functions
    uint16_t compute_tag(uint64_t hash);
    bool could_contain(uint16_t entry_bloom, uint64_t hash);
    size_t next_pow_2(size_t n);
    static void initialize_tag_table();

public:
    // Memory usage getter for logging
    size_t get_memory_usage() const {
        return (directory_size + 1) * sizeof(uint64_t) + tuple_count * sizeof(HashTuple);
    }
};

}