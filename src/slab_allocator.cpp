// slab_allocator.cpp

#include <cstdlib>
#include <algorithm>
#include "slab_allocator.hpp"
#include "Unchained.hpp"

namespace Contest{

    ///// Small Chunk /////

    // Struct's function that allocates a Small Chunk at given memory
    SmallChunk* SmallChunk::allocate_at_mem(void* mem) {
        SmallChunk* chunk = reinterpret_cast<SmallChunk*>(mem);
        chunk->next = nullptr;
        chunk->used_bytes = 0;
        chunk->capacity = SMALL_CHUNK_SIZE - sizeof(SmallChunk);
        return chunk;
    }

    // returns a pointer where the tuples start in the small chunk
    uint8_t* SmallChunk::tuple_area(){
        return reinterpret_cast<uint8_t*>(this) + sizeof(SmallChunk);
    }

    // returns the bytes remaining in the tuple area
    uint32_t SmallChunk::remaining_bytes() {
        return capacity - used_bytes;
    }

    // allocates tuple in small chunk and returns its address to fill it with data
    HashTuple* SmallChunk::allocate_tuple() {
        HashTuple* tuple = reinterpret_cast<HashTuple*>(tuple_area() + used_bytes);
        used_bytes += sizeof(HashTuple);
        return tuple;
    }

    ///// Level 1 Global Allocator /////

    // Constructor
    GlobalAllocator::GlobalAllocator(size_t build_rows) {
        
        // preallocates memory for each thread
        size_t estimated_bytes = build_rows * sizeof(HashTuple) * 3 / 2;
        region_size = ((estimated_bytes / THREADS_NUM) + LARGE_CHUNK_SIZE - 1) / LARGE_CHUNK_SIZE * LARGE_CHUNK_SIZE;
        region_size = std::max(region_size, LARGE_CHUNK_SIZE);  // obviously not used in our context, just good practise
        total_size = region_size * THREADS_NUM;
        regions = static_cast<uint8_t*>(aligned_alloc(64, total_size));

        for (size_t i = 0; i < THREADS_NUM; i++) {
            region_offsets[i] = 0;
        }
    }

    // Destructor
    GlobalAllocator::~GlobalAllocator() {
        std::free(regions);
    }

    // Allocates a new large chunk for the thread that needs it, called inside threads
    void* GlobalAllocator::allocate_large_chunk(size_t thread_id) {
        
        // returns memory from preallocated area
        size_t region_start = thread_id * region_size; 
        size_t& region_offset = region_offsets[thread_id];

        if (region_offset + LARGE_CHUNK_SIZE <= region_size) {
            void* new_large_chunk = regions + region_start + region_offset;
            region_offset += LARGE_CHUNK_SIZE;
            return new_large_chunk;
        }
        
        // Allocates new large chunk if thread's region has been depleted
        return aligned_alloc(64, LARGE_CHUNK_SIZE);
    }

    // frees large chunks after done building the adjacency array in the hash table
    void GlobalAllocator::free_large_chunk(void* ptr) {
        uint8_t* p = static_cast<uint8_t*>(ptr);

        // preallocated regions are handled in destructor
        if (p >= regions && p < regions + total_size) {
            return;
        }

        std::free(ptr);
    }

    ///// Level 2 Bump Allocator /////

    // Constructor
    Level2BumpAllocator::Level2BumpAllocator()
     :  current_large_chunk(nullptr),
        large_chunk_offset(0),
        large_chunk_remaining(0) {}

    // Gets new large chunk allocated from Level 1
    void Level2BumpAllocator::add_large_chunk(void* new_large_chunk) {
        current_large_chunk = reinterpret_cast<uint8_t*>(new_large_chunk);
        large_chunk_offset = 0;
        large_chunk_remaining = LARGE_CHUNK_SIZE;
    }

    // Current large chunk's remaining bytes
    size_t Level2BumpAllocator::remaining_bytes() const {
        return large_chunk_remaining;
    }

    // carve a Small Chunk inside the current Large Chunk
    SmallChunk* Level2BumpAllocator::allocate_small_chunk() {
        void* small_chunk_mem = current_large_chunk + large_chunk_offset;
        large_chunk_offset += SMALL_CHUNK_SIZE;
        large_chunk_remaining -= SMALL_CHUNK_SIZE;
        return SmallChunk::allocate_at_mem(small_chunk_mem);
    }

    ///// Level 3 Bump Allocator /////

    // Constructor
    Level3BumpAllocator::Level3BumpAllocator()
     :  first_chunk(nullptr),
        last_chunk(nullptr),
        current_chunk(nullptr) {}

    // Getters
    SmallChunk* Level3BumpAllocator::get_first() const { 
    return first_chunk; 
    }

    SmallChunk* Level3BumpAllocator::get_last() const { 
    return last_chunk; 
    }

    SmallChunk* Level3BumpAllocator::get_current() const { 
    return current_chunk; 
    }

    // Gets new small chunk allocated from level 2
    void Level3BumpAllocator::add_small_chunk(SmallChunk* new_small_chunk) {
        if (first_chunk == nullptr) {
            first_chunk = new_small_chunk;
            last_chunk = new_small_chunk;
            current_chunk = new_small_chunk;
        }
        else {
            last_chunk->next = new_small_chunk;
            last_chunk = new_small_chunk;
            current_chunk = new_small_chunk;   
        }
    }

    /// Current small chunk's remaining bytes
    size_t Level3BumpAllocator::remaining_bytes() const {
        if (current_chunk == nullptr) {
            return 0;
        }
        return current_chunk->remaining_bytes();
    }

    // carve a HashTuple inside the current Small Chunk
    HashTuple* Level3BumpAllocator::allocate_hash_tuple() {
        return current_chunk->allocate_tuple();
    }

    // merge another small chunk list from a partition, to this one
    void Level3BumpAllocator::merge(Level3BumpAllocator& other_partition) {
        
        // empty other partition
        if (other_partition.first_chunk == nullptr) {
            return;
        }

        // empty main partition
        if (first_chunk == nullptr) {
            first_chunk = other_partition.first_chunk;
            last_chunk = other_partition.last_chunk;
        }
        else {   // both partitions have tuples
            last_chunk->next = other_partition.first_chunk;
            last_chunk = other_partition.last_chunk;
        }

        // make the other partition that got merged null
        other_partition.first_chunk   = nullptr;
        other_partition.last_chunk    = nullptr;
        other_partition.current_chunk = nullptr;
    }

    ///// Slab Allocator /////

    // constructor using a reference to the global allocator
    SlabAllocator::SlabAllocator(GlobalAllocator& global_allocator, size_t thread_id) 
      : level1(global_allocator), level2(), my_thread_id(thread_id) {
        
        for (size_t i = 0; i < PARTITION_NUM; i++) {
            tuples_in_partition[i] = 0;
        }
    }
    
    SlabAllocator::~SlabAllocator() {
        for (void* large_chunk : my_large_chunks) {
            level1.free_large_chunk(large_chunk);
        }
    }

    // getters
    Level3BumpAllocator& SlabAllocator::get_level3(size_t partition_idx) {
        return level3[partition_idx];
    }

    size_t SlabAllocator::get_count(size_t partition_idx) const {
        return tuples_in_partition[partition_idx];
    }

    // consume tuples
    // follows exactly the logic of the paper
    void SlabAllocator::consume_tuple(HashTuple  const& tuple) {

        uint64_t partition = tuple.hash >> (64 - PARTITION_BITS);

        if (level3[partition].remaining_bytes() < sizeof(HashTuple)) {
            if (level2.remaining_bytes() < SMALL_CHUNK_SIZE) {
                void* large_chunk = level1.allocate_large_chunk(my_thread_id);
                my_large_chunks.push_back(large_chunk);
                level2.add_large_chunk(large_chunk);
            }
            level3[partition].add_small_chunk(level2.allocate_small_chunk());
        }

        *level3[partition].allocate_hash_tuple() = tuple;

        tuples_in_partition[partition] += 1;

    } 
}
