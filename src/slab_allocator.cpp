// slab_allocator.cpp

#include <cstdlib>
#include "slab_allocator.hpp"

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

    // Allocates a new large chunk for the thread that needs it, called inside threads
    void* GlobalAllocator::allocate_large_chunk() {
        return aligned_alloc(64, LARGE_CHUNK_SIZE);
    }

    // frees large chunks after done building the adjacency array in the hash table
    void free_large_chunk(void* ptr) {
        free(ptr);
    }

    ///// Level 2 Bump Allocator /////



}


