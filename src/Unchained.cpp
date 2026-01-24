// Unchained.cpp

#include "Unchained.hpp"
#include "tuple_collector.hpp"

#include <cmath>
#include <thread>


namespace Contest {

// Static members
uint16_t UnchainedHashtable::tags[2048];
bool UnchainedHashtable::tags_initialized =false;

UnchainedHashtable::UnchainedHashtable()
    :directory_raw(nullptr),
     directory(nullptr),
     directory_size(0),
     tuples(nullptr),
     tuple_count(0),
     shift(0)
{
    if(!tags_initialized) {initialize_tag_table();} // create precomputed tag table which all instances of unchained share
}

UnchainedHashtable::~UnchainedHashtable() {
    delete[] directory_raw; delete[] tuples;
}

// ---------------------------------------------------------------------------------------------
// Build and probe (like public apis)
// ---------------------------------------------------------------------------------------------

// Build the hashtable from build-side tuples (previous single threaded version, not used)
void UnchainedHashtable::build(std::vector<HashTuple>& build_tuples) {
    
    clear(); // reset previous memory to reuse same instance

    tuple_count = build_tuples.size();
    if (tuple_count == 0) {empty_directory(); return;} // edge case with 0 build tuples

    compute_directory_params(); // directory_size + shift + mem allocation

    std::vector<size_t> counts(directory_size, 0);
    count_tuples_per_slot(build_tuples, counts); // count tuples per slot

    std::vector<size_t> offsets(directory_size, 0);
    compute_offsets_from_counts(counts, offsets); // prefix sums, starts of buckets/slots

    std::vector<size_t> write_pos(directory_size, 0);
    tuples_into_adj_array(build_tuples, offsets, write_pos); // place tuples in adj array

    build_bloom_and_directory(offsets, counts); // bloom + directory entries
}

// New parallel build from collected tuples
void UnchainedHashtable::build_parallel(const CollectedTuples& collected_tuples) {

    clear(); // reset prev memory

    tuple_count = collected_tuples.total_tuples;
    if (tuple_count == 0) {empty_directory(); return;} // edge case

    compute_directory_params_for_count(tuple_count); // directory_size + shift + mem_allocation

    // base index [p] = where each parition starts in tuples array
    size_t base_index[PARTITION_NUM];
    base_index[0]= 0;
    for (size_t p = 1; p < PARTITION_NUM; ++p) {
        base_index[p] = base_index[p-1]+ collected_tuples.partitions[p-1].tuple_count;
    }
    

    // one thread per partition
    std::thread threads[PARTITION_NUM];
    for(size_t p=0; p<PARTITION_NUM; ++p) {
        threads[p] = std::thread(
            &UnchainedHashtable::post_process_partition,
            this,
            p,
            std::cref(collected_tuples.partitions[p]),
            base_index[p]
        );
    }

    // wait threads to finish
    for(size_t p=0; p<PARTITION_NUM; ++p) {threads[p].join();}
}


// Search for key and return all matching rows from build side
void UnchainedHashtable::probe(int32_t key, std::vector<uint32_t>& out) {

    if (!tuple_count || !directory_size || directory == nullptr) {return;} // empty

    uint64_t h = hash32(key);
    lookup(key, h, out);
}

// ---------------------------------------------------------------------------------------------
// Internal helpers for build (both single threaded and parallel)
// ---------------------------------------------------------------------------------------------

void UnchainedHashtable::clear() {
    // Allow reusing the same object for multiple builds
    delete[] directory_raw;
    delete[] tuples;
    directory_raw = nullptr;
    directory = nullptr;
    directory_size= 0;
    tuples = nullptr;
    tuple_count = 0;
    shift = 0;
}

// Edge case, create minimal empty table
void UnchainedHashtable::empty_directory() {
    directory_size = 1;
    directory_raw = new uint64_t[directory_size + 1];
    std::fill(directory_raw, directory_raw + directory_size + 1, 0);
    directory = directory_raw + 1;
    tuples = nullptr;
    directory[-1] = 0;
    directory[0] = 0;
    shift = 64;
}

// Single threaded build helpers, not used
void UnchainedHashtable::compute_directory_params() {
    // Directory size based on paper: min(power of two) >= 1.125* tuple_count
    double temp = 1.125* static_cast<double>(tuple_count);
    size_t temp_ceil = static_cast<size_t>(std::ceil(temp));
    directory_size = next_pow_2(temp_ceil);
    
    // Compute k where directory_size = 2^k
    uint32_t k= 0;
    while ((size_t(1) << k) < directory_size) { ++k;}
    
    // Use the top k bits of 64-bit hash as slot index (slot = hash >> shift) according to paper
    shift = 64 -k;

    // Directory and tuples buffer mem allocations
    directory_raw = new uint64_t[directory_size + 1];
    std::fill(directory_raw, directory_raw + directory_size + 1, 0);
    directory = directory_raw + 1;
    tuples = new HashTuple[tuple_count];

    // directory[-1] points to start of tuples array (bloom = 0)
    directory[-1] = (static_cast<uint64_t>(reinterpret_cast<uintptr_t>(tuples)) << 16);
}

// First pass (how many tuples in each slot)
void UnchainedHashtable::count_tuples_per_slot(std::vector<HashTuple>& build_tuples, std::vector<size_t>& counts) {

    for (size_t i = 0; i < tuple_count; ++i) {
        uint64_t h = hash32(build_tuples[i].key);
        build_tuples[i].hash= h;

        uint64_t slot = h >> shift;
        counts[slot]++;
    }
}

// Compute start offsets (prefix sums) per slot
void UnchainedHashtable::compute_offsets_from_counts(std::vector<size_t>& counts, std::vector<size_t>& offsets) {
    
    size_t current = 0;
    for (size_t i= 0; i < directory_size; ++i) {
        offsets[i] = current; // start index of bucket i
        current += counts[i]; // continue by bucket size
    }
}

// Second pass, tuples into adjacency array according to their slots (write_pos holds the current write index per slot)
void UnchainedHashtable::tuples_into_adj_array(const std::vector<HashTuple>& build_tuples, const std::vector<size_t>& offsets, std::vector<size_t>& write_pos) {
    write_pos = offsets; // current write position per slot

    for (size_t i = 0; i < tuple_count; ++i) {
        uint64_t h = build_tuples[i].hash;
        // place position in adjacency array
        uint64_t slot = h >> shift;
        size_t pos = write_pos[slot];

        tuples[pos] = build_tuples[i];
        write_pos[slot]++; // update write index
    }
}

// Build bloom filters and directory 64-bit entries [pointer to end of bucket(upper 48)| bloom(lower 16)]
void UnchainedHashtable::build_bloom_and_directory(const std::vector<size_t>& offsets, const std::vector<size_t>& counts) {

    std::vector<uint16_t> blooms(directory_size, 0); // bloom filter per slot

    // OR all tags of tuples in each bucket and update blooms 
    for (size_t slot = 0; slot < directory_size; ++slot) {
        size_t start = offsets[slot];
        size_t end = start+counts[slot];
        uint16_t bfilter = 0; // start with empty bloom 

        for (size_t i = start; i < end; ++i) {
            uint64_t h = tuples[i].hash;
            uint16_t tag = compute_tag(h);
            bfilter |= tag;
        }

        blooms[slot] = bfilter;
    }

    // Directory entries section [pointer to end of bucket(upper 48)| bloom(lower 16)]
    for (size_t slot = 0; slot < directory_size; ++slot) {
        // create pointer just after last tuple in the slot
        size_t end_index = offsets[slot] + counts[slot];
        HashTuple* end_ptr = tuples + end_index;

        uint64_t ptr = reinterpret_cast<uint64_t>(end_ptr); // pointer to 64-bit int
        uint64_t bloom = static_cast<uint16_t>(blooms[slot]); 
        directory[slot] = (ptr << 16) | bloom; // make room for bloom and add it
    }
}

// New helpers for parallel build
void UnchainedHashtable::compute_directory_params_for_count(size_t total_tuples) {
    // Directory size based on paper: min(power of two) >= 1.125* tuple_count
    double temp = 1.125* static_cast<double>(total_tuples);
    size_t temp_ceil = static_cast<size_t>(std::ceil(temp));
    directory_size = next_pow_2(temp_ceil);

    // now ensure that dir_size >= numPartitions
    directory_size= std::max(directory_size, PARTITION_NUM);

    // Compute k where directory_size = 2^k
    uint32_t k= 0;
    while ((size_t(1) << k) < directory_size) { ++k;}

    // Use the top k bits of 64-bit hash as slot index (slot = hash >> shift) according to paper
    shift = 64 -k;

    // Allocate directory_raw with size+1 to enable directory[-1] usage
    directory_raw = new uint64_t[directory_size +1];
    std::fill(directory_raw, directory_raw + directory_size+ 1, 0);
    directory = directory_raw + 1;

    tuples = new HashTuple[total_tuples];

    // directory[-1] to point to start of tuples array (bloom here zero)
    directory[-1] = (static_cast<uint64_t>(reinterpret_cast<uintptr_t>(tuples)) << 16);
}

// How many slots per partition
size_t UnchainedHashtable::slots_per_partition(size_t dir_size) {
    return dir_size / PARTITION_NUM;
}

// Get [start,end) slot range for a paritition
void UnchainedHashtable::slot_range_for_partition(size_t partition, size_t dir_size, size_t& start, size_t& end) {
    size_t slots_per_part = slots_per_partition(dir_size);
    start = partition * slots_per_part;
    end = start + slots_per_part;
}

// Post-process a single partition (runs in its own thread)
void UnchainedHashtable::post_process_partition(size_t partition_id, const PartitionTuples& part, size_t base_index) {

    size_t slot_start, slot_end;
    slot_range_for_partition(partition_id, directory_size, slot_start, slot_end);

    // 1. Counting pass
    part.for_each_tuple([&](const HashTuple& tuple) {
        uint64_t slot = tuple.hash >> shift;
        directory[slot] += (static_cast<uint64_t>(sizeof(HashTuple)) << 16);
        directory[slot] |= compute_tag(tuple.hash);
    });

    // 2. Prefix sum pass
    uint8_t* cur = reinterpret_cast<uint8_t*>(tuples + base_index);
    for (size_t i = slot_start; i < slot_end; ++i) {
        uint64_t val = directory[i] >> 16; 
        uint16_t bloom = static_cast<uint16_t>(directory[i]);
        // store start pointer (current position) with bloom
        directory[i] = (static_cast<uint64_t>(reinterpret_cast<uintptr_t>(cur)) << 16) | bloom;
        cur += val;
    }

    // 3. Copy pass
    part.for_each_tuple([&](const HashTuple& tuple) {
        uint64_t slot = tuple.hash >> shift;
        HashTuple* target = reinterpret_cast<HashTuple*>(directory[slot] >> 16);
        *target = tuple;
        directory[slot] += (static_cast<uint64_t>(sizeof(HashTuple)) << 16);
    });
}


// ---------------------------------------------------------------------------------------------
// Internal helpers for probe
// ---------------------------------------------------------------------------------------------

// Internal lookup path like paper
void UnchainedHashtable::lookup(int32_t key, uint64_t hash, std::vector<uint32_t>& out) {
    uint64_t slot = hash >> shift;
    uint64_t entry = directory[slot];
    uint64_t entry_bloom = static_cast<uint16_t>(entry); // take the low 16 bits for bloom

    if (!could_contain(entry_bloom, hash)) {return;} // definetely not match in this slot

    produce_matches(key, slot, entry, out); // possible matches, scan the bucket
}

void UnchainedHashtable::produce_matches(int32_t key, size_t slot, uint64_t entry, std::vector<uint32_t>& out) {
    // Start pointer = previous slot's end
    uint64_t prev_entry = directory[slot-1];
    HashTuple* start = reinterpret_cast<HashTuple*>(prev_entry >> 16); 
  
    // End pointer = upper 48 bits of current directory entry
    HashTuple* end = reinterpret_cast<HashTuple*>(entry >> 16);

    // From [start,end) to return matching row_ids
    for (HashTuple* cur = start; cur!= end; ++cur) {
        if(cur->key == key) {
            out.push_back(cur->row_id);
        }
    }
}

// ---------------------------------------------------------------------------------------------
// Helper Functions
// ---------------------------------------------------------------------------------------------

uint64_t UnchainedHashtable::hash32(int32_t key, uint32_t seed) {
    uint32_t ukey = static_cast<uint32_t>(key); // key as uint32 for CRC
    uint64_t k = 0x8648DBDBULL; // mixing constant from paper
#ifdef __ARM_FEATURE_CRC32
    uint32_t crc = __crc32cw(seed, ukey);
#else
    uint32_t crc = _mm_crc32_u32(seed, ukey);
#endif
    uint64_t mul = (k << 32) + 1ULL; // imul from paper to spread the 32-bit crc into 64 bits
    return static_cast<uint64_t>(crc) * mul;
}

// Map hash suffix to 4-bit tag using the precomputed tag table as in paper
uint16_t UnchainedHashtable::compute_tag(uint64_t hash) {
    // 
    uint32_t h32 = static_cast<uint32_t>(hash);
    uint32_t tag_idx = h32 >> (32-11); // 0..2047
    return tags[tag_idx];
}

bool UnchainedHashtable::could_contain(uint16_t entry_bloom, uint64_t hash) {
    uint32_t tag = compute_tag(hash);
    // return true if if all bits of tag are contained in entry_bloom
    return !(tag & ~entry_bloom);
}

// Next power of 2 >=n
size_t UnchainedHashtable::next_pow_2(size_t n) {
    if (n <= 1) return 1;
    size_t p = 1;
    while (p < n) { p <<= 1;}
    return p;
}

// Simple xorshift32 from paper George Marsaglia. "Xorshift RNGs"
static uint32_t xorshift32(uint32_t& state) {
    uint32_t x = state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    state = x;
    return x;
}

// Build the precomputed lookup tag table to have the distinct 4-bit bloom tags
void UnchainedHashtable::initialize_tag_table() {
    // We want all the C(16,4)=1820 16-bit patterns with exactly 4 bits set
    int tag_bits = 16;
    int tag_table_size = 2048; // (1820 distinct and then padding)
    int count = 0;

    for (int b0 =0; b0 < tag_bits && count < 1820; ++b0) {
        for (int b1 = b0 + 1; b1 < tag_bits && count < 1820; ++b1) {
            for (int b2 = b1 + 1; b2 < tag_bits && count < 1820; ++b2) {
                for (int b3 = b2 + 1; b3 < tag_bits && count < 1820; ++b3) {
                    uint16_t pattern = 0;

                    pattern |= static_cast<uint16_t>(1u << b0);
                    pattern |= static_cast<uint16_t>(1u << b1);
                    pattern |= static_cast<uint16_t>(1u << b2);
                    pattern |= static_cast<uint16_t>(1u << b3);

                    tags[count] = pattern;
                    count++;
                }
            }
        }

    }

    // we pad this lookup table to 2048 entries with uniformly random sampled tags (paper)
    // we use a simple xorshift32
    uint32_t state = 0x67676767u;
    for (int i = count; i < tag_table_size; ++i) {
        uint32_t temp = xorshift32(state);
        uint32_t idx = temp % 1820; // pick one of the 1820 patterns
        tags[i] = tags[idx];
    }

    tags_initialized = true;
}

}