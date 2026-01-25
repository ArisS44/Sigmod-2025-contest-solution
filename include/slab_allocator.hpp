// slab_allocator.hpp
// 3-level slab allocator for hash-join tuple collection

#pragma once

#include <cstdint>
#include <cstddef>
#include <vector>
#include <atomic>

namespace Contest {

    // Forward declaration (defined in Unchained.hpp)
    struct HashTuple;

    // constants
    constexpr size_t LARGE_CHUNK_SIZE = 2 * 1024 * 1024;  // 2MB
    constexpr size_t SMALL_CHUNK_SIZE = 20 * 1024;        // 20KB
    constexpr size_t PARTITION_NUM = 16;
    constexpr size_t THREADS_NUM   = PARTITION_NUM;
    // compute log2 at compile time for power of 2 values to find partition bits
    constexpr size_t log2_constexpr(size_t partition_num) {
        size_t bits = 0;
        while (partition_num > 1) {
            partition_num >>= 1;
            ++bits;
        }
        return bits;
    }
    constexpr size_t PARTITION_BITS = log2_constexpr(PARTITION_NUM);


    // Small chunk struct
    // It contains a header with its capacity,size and the next chunk
    // after the header, we store tuples 
    struct SmallChunk {
        
        // SmallChunk header
        SmallChunk* next;
        uint32_t used_bytes;
        uint32_t capacity;

        // Struct's function that allocates a Small Chunk at given memory
        static SmallChunk* allocate_at_mem(void* mem);

        // returns a pointer where the tuples start in the small chunk
        uint8_t* tuple_area();

        // returns the bytes remaining in the tuple area
        uint32_t remaining_bytes();

        // allocates tuple in small chunk and returns its address to fill it with data
        HashTuple* allocate_tuple();
    };

    // Level 1: Global allocator
    // used by all threads : allocates Large Chunks of LARGE_CHUNK_SIZE to threads
    // the chunk tracking is done per-thread in SlabAllocator
    class GlobalAllocator {
        
        private:

            uint8_t* regions;     // huge preallocated memory block that contains a region for each thread
            size_t total_size;
            size_t region_size;
            size_t region_offsets[THREADS_NUM];  // where its thread is in its region

        public:

            // Constructor,Destructor
            explicit GlobalAllocator(size_t build_rows);
            ~GlobalAllocator();

            // Allocates a new large chunk for the thread that needs it, called inside threads
            void* allocate_large_chunk(size_t thread_id);

            // frees a large chunk
            void free_large_chunk(void* ptr);

            // getter for memory logging
            size_t get_total_preallocated() const { return total_size; }
    };

    // Level 2: per-thread Bump allocator
    // carves SmallChunks inside the LargeChunks given from Level 1
    class Level2BumpAllocator {

        private:

            uint8_t* current_large_chunk;
            size_t large_chunk_offset;
            size_t large_chunk_remaining;

        public:

            // Constructor
            Level2BumpAllocator();

            // Gets new large chunk allocated from Level 1
            void add_large_chunk(void* new_large_chunk);

            // Current large chunk's remaining bytes
            size_t remaining_bytes() const;

            // carve a Small Chunk inside the current Large Chunk
            SmallChunk* allocate_small_chunk();
    };

    // Level 3: per-partition bump allocator
    // carves HashTuples inside the SmallChunks given from Level 2
    class Level3BumpAllocator {

        private:

            SmallChunk* first_chunk;
            SmallChunk* last_chunk;
            SmallChunk* current_chunk;

        public:

            // Constructor
            Level3BumpAllocator();

            // Getters
            SmallChunk* get_first() const;
            SmallChunk* get_last() const;
            SmallChunk* get_current() const;

            // Gets new small chunk allocated from level 2
            void add_small_chunk(SmallChunk* new_small_chunk);

            /// Current small chunk's remaining bytes
            size_t remaining_bytes() const;

            // carve a HashTuple inside the current Small Chunk
            HashTuple* allocate_hash_tuple();

            // merge another small chunk list from a partition, to this one
            void merge(Level3BumpAllocator& other_partition);
    };


    // per-thread 3-level Slab Allocator for tuple collection 
    class SlabAllocator {

        private:

            GlobalAllocator&    level1;   // reference because its used by all slab allocators in each thread
            Level2BumpAllocator level2;
            Level3BumpAllocator level3[PARTITION_NUM];    // one Level3 allocator for each partition
            size_t tuples_in_partition[PARTITION_NUM];
            std::vector<void*> my_large_chunks;          // tracks thread's large chunks
            size_t my_thread_id;                        // helps get memory from level 1

        public:

            // constructor using a reference to the global allocator
            explicit SlabAllocator(GlobalAllocator& global_allocator, size_t thread_id);
            ~SlabAllocator();

            // consume a HashTuple and store it using the 3 level memory system
            // follows the logic from the assignment paper
            void consume_tuple(HashTuple const& tuple);

            // getters
            Level3BumpAllocator& get_level3(size_t partition_idx);
            size_t get_count(size_t partition_idx) const;
    };

}