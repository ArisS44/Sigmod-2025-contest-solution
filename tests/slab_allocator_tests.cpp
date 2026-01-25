// Tests for 3-level Slab Allocator
#include <catch2/catch_test_macros.hpp>
#include "../include/slab_allocator.hpp"
#include "../include/Unchained.hpp"
#include <vector>
#include <cstdlib>

using namespace Contest;

// SmallChunk tests 

TEST_CASE("SmallChunk allocation and tuple storage") {
    void* mem = std::malloc(SMALL_CHUNK_SIZE);
    REQUIRE(mem != nullptr);
    
    SmallChunk* chunk = SmallChunk::allocate_at_mem(mem);
    
    REQUIRE(chunk != nullptr);
    REQUIRE(chunk->next == nullptr);
    REQUIRE(chunk->used_bytes == 0);
    REQUIRE(chunk->capacity == SMALL_CHUNK_SIZE - sizeof(SmallChunk));
    
    size_t initial = chunk->remaining_bytes();
    HashTuple* t1 = chunk->allocate_tuple();
    HashTuple* t2 = chunk->allocate_tuple();
    HashTuple* t3 = chunk->allocate_tuple();
    
    REQUIRE(chunk->remaining_bytes() == initial - 3 * sizeof(HashTuple));
    REQUIRE(t2 == t1 + 1);
    REQUIRE(t3 == t2 + 1);
    REQUIRE(chunk->used_bytes == 3 * sizeof(HashTuple));
    
    std::free(mem);
}

// GlobalAllocator tests

TEST_CASE("GlobalAllocator allocation and regions") {
    GlobalAllocator alloc(10000000);
    
    void* c1 = alloc.allocate_large_chunk(0);
    void* c2 = alloc.allocate_large_chunk(0);
    void* c3 = alloc.allocate_large_chunk(1);
    
    REQUIRE(c1 != nullptr);
    REQUIRE(c2 != nullptr);
    REQUIRE(c3 != nullptr);
    REQUIRE(c1 != c2);
    REQUIRE(c1 != c3);
    
    uint8_t* p1 = static_cast<uint8_t*>(c1);
    uint8_t* p2 = static_cast<uint8_t*>(c2);
    REQUIRE(p2 > p1);
    REQUIRE(static_cast<size_t>(p2 - p1) == LARGE_CHUNK_SIZE);
    
    alloc.free_large_chunk(c1);
    alloc.free_large_chunk(c2);
    alloc.free_large_chunk(c3);
}

TEST_CASE("GlobalAllocator overflow handling when region exhausted") {
    GlobalAllocator alloc(10);
    
    std::vector<void*> chunks;
    for (int i = 0; i < 10; i++) {
        void* c = alloc.allocate_large_chunk(0);
        REQUIRE(c != nullptr);
        chunks.push_back(c);
    }
    
    for (void* c : chunks) {
        alloc.free_large_chunk(c);
    }
}

// Level2BumpAllocator tests

TEST_CASE("Level2 carves small chunks from large chunk") {
    GlobalAllocator global(100000);
    Level2BumpAllocator level2;
    
    REQUIRE(level2.remaining_bytes() == 0);
    
    void* large = global.allocate_large_chunk(0);
    level2.add_large_chunk(large);
    REQUIRE(level2.remaining_bytes() == LARGE_CHUNK_SIZE);
    
    SmallChunk* s1 = level2.allocate_small_chunk();
    REQUIRE(s1 != nullptr);
    REQUIRE(level2.remaining_bytes() == LARGE_CHUNK_SIZE - SMALL_CHUNK_SIZE);
    
    SmallChunk* s2 = level2.allocate_small_chunk();
    REQUIRE(s2 != s1);
    REQUIRE(level2.remaining_bytes() == LARGE_CHUNK_SIZE - 2 * SMALL_CHUNK_SIZE);
}

// Level3BumpAllocator tests

TEST_CASE("Level3 linked list and tuple allocation") {
    GlobalAllocator global(100000);
    Level2BumpAllocator level2;
    void* large = global.allocate_large_chunk(0);
    level2.add_large_chunk(large);
    
    SmallChunk* c1 = level2.allocate_small_chunk();
    SmallChunk* c2 = level2.allocate_small_chunk();
    
    Level3BumpAllocator level3;
    REQUIRE(level3.get_first() == nullptr);
    REQUIRE(level3.get_last() == nullptr);
    REQUIRE(level3.remaining_bytes() == 0);
    
    level3.add_small_chunk(c1);
    REQUIRE(level3.get_first() == c1);
    REQUIRE(level3.get_last() == c1);
    REQUIRE(level3.get_current() == c1);
    REQUIRE(level3.remaining_bytes() == c1->remaining_bytes());
    
    level3.add_small_chunk(c2);
    REQUIRE(level3.get_first() == c1);
    REQUIRE(level3.get_last() == c2);
    REQUIRE(level3.get_current() == c2);
    REQUIRE(c1->next == c2);
    REQUIRE(c2->next == nullptr);
    
    HashTuple* t1 = level3.allocate_hash_tuple();
    t1->key = 42;
    t1->row_id = 100;
    t1->hash = 0xDEADBEEF;
    
    HashTuple* t2 = level3.allocate_hash_tuple();
    t2->key = 43;
    
    REQUIRE(t1->key == 42);
    REQUIRE(t1->row_id == 100);
    REQUIRE(t1->hash == 0xDEADBEEF);
    REQUIRE(t2->key == 43);
    REQUIRE(t2 == t1 + 1);
}

TEST_CASE("Level3 fills chunk completely") {
    GlobalAllocator global(100000);
    Level2BumpAllocator level2;
    void* large = global.allocate_large_chunk(0);
    level2.add_large_chunk(large);
    
    SmallChunk* c1 = level2.allocate_small_chunk();
    
    Level3BumpAllocator level3;
    level3.add_small_chunk(c1);
    
    size_t tuples_per_chunk = (SMALL_CHUNK_SIZE - sizeof(SmallChunk)) / sizeof(HashTuple);
    
    for (size_t i = 0; i < tuples_per_chunk; ++i) {
        HashTuple* t = level3.allocate_hash_tuple();
        t->key = static_cast<int32_t>(i);
    }
    
    REQUIRE(c1->used_bytes == tuples_per_chunk * sizeof(HashTuple));
    REQUIRE(c1->remaining_bytes() < sizeof(HashTuple));
    
    HashTuple* tuples = reinterpret_cast<HashTuple*>(c1->tuple_area());
    for (size_t i = 0; i < tuples_per_chunk; ++i) {
        REQUIRE(tuples[i].key == static_cast<int32_t>(i));
    }
}

TEST_CASE("Level3 merge") {
    GlobalAllocator global(100000);
    Level2BumpAllocator level2;
    void* large = global.allocate_large_chunk(0);
    level2.add_large_chunk(large);
    
    SmallChunk* c1 = level2.allocate_small_chunk();
    SmallChunk* c2 = level2.allocate_small_chunk();
    SmallChunk* c3 = level2.allocate_small_chunk();
    
    HashTuple* t1 = c1->allocate_tuple();
    t1->key = 100;
    HashTuple* t2 = c3->allocate_tuple();
    t2->key = 200;
    
    Level3BumpAllocator main_part;
    main_part.add_small_chunk(c1);
    main_part.add_small_chunk(c2);
    
    Level3BumpAllocator other_part;
    other_part.add_small_chunk(c3);
    
    main_part.merge(other_part);
    
    REQUIRE(main_part.get_first() == c1);
    REQUIRE(main_part.get_last() == c3);
    REQUIRE(c2->next == c3);
    REQUIRE(other_part.get_first() == nullptr);
    REQUIRE(other_part.get_last() == nullptr);
    
    SmallChunk* chunk = main_part.get_first();
    HashTuple* first_tuple = reinterpret_cast<HashTuple*>(chunk->tuple_area());
    REQUIRE(first_tuple->key == 100);
    
    chunk = main_part.get_last();
    HashTuple* last_tuple = reinterpret_cast<HashTuple*>(chunk->tuple_area());
    REQUIRE(last_tuple->key == 200);
    
    Level3BumpAllocator empty_part;
    main_part.merge(empty_part);
    REQUIRE(main_part.get_last() == c3);
}

// SlabAllocator tests

TEST_CASE("SlabAllocator partitioning") {
    GlobalAllocator global(100000);
    SlabAllocator slab(global, 0);
    
    // Use hash values that map to specific partitions based on PARTITION_BITS
    HashTuple t0;
    t0.key = 1;
    t0.row_id = 0;
    t0.hash = static_cast<uint64_t>(0) << (64 - PARTITION_BITS);  // partition 0
    slab.consume_tuple(t0);
    
    HashTuple t_last;
    t_last.key = 2;
    t_last.row_id = 1;
    t_last.hash = static_cast<uint64_t>(PARTITION_NUM - 1) << (64 - PARTITION_BITS);  // last partition
    slab.consume_tuple(t_last);
    
    HashTuple t_mid;
    t_mid.key = 3;
    t_mid.row_id = 2;
    t_mid.hash = static_cast<uint64_t>(PARTITION_NUM / 2) << (64 - PARTITION_BITS);  // middle partition
    slab.consume_tuple(t_mid);
    
    REQUIRE(slab.get_count(0) == 1);
    REQUIRE(slab.get_count(PARTITION_NUM / 2) == 1);
    REQUIRE(slab.get_count(PARTITION_NUM - 1) == 1);
    REQUIRE(slab.get_count(1) == 0);
    
    for (size_t p = 0; p < PARTITION_NUM; ++p) {
        HashTuple t;
        t.key = static_cast<int32_t>(p + 10);
        t.row_id = static_cast<uint32_t>(p);
        t.hash = static_cast<uint64_t>(p) << (64 - PARTITION_BITS);
        slab.consume_tuple(t);
    }
    
    for (size_t p = 0; p < PARTITION_NUM; ++p) {
        REQUIRE(slab.get_count(p) >= 1);
    }
}

TEST_CASE("SlabAllocator multiple chunks, overflow of small chunk") {
    GlobalAllocator global(100000);
    SlabAllocator slab(global, 0);
    
    size_t tuples_per_chunk = (SMALL_CHUNK_SIZE - sizeof(SmallChunk)) / sizeof(HashTuple);
    size_t num_tuples = tuples_per_chunk + 10;
    
    for (size_t i = 0; i < num_tuples; ++i) {
        HashTuple t;
        t.key = static_cast<int32_t>(i * 2);
        t.row_id = static_cast<uint32_t>(i);
        t.hash = 0x0000000000000000;
        slab.consume_tuple(t);
    }
    
    REQUIRE(slab.get_count(0) == num_tuples);
    
    SmallChunk* first = slab.get_level3(0).get_first();
    REQUIRE(first != nullptr);
    REQUIRE(first->next != nullptr);
    
    SmallChunk* chunk = first;
    size_t count = 0;
    while (chunk != nullptr) {
        HashTuple* tuples = reinterpret_cast<HashTuple*>(chunk->tuple_area());
        size_t num_in_chunk = chunk->used_bytes / sizeof(HashTuple);
        for (size_t i = 0; i < num_in_chunk; ++i) {
            REQUIRE(tuples[i].key == static_cast<int32_t>(count * 2));
            count++;
        }
        chunk = chunk->next;
    }
    REQUIRE(count == num_tuples);
}

TEST_CASE("SlabAllocator large scale") {
    GlobalAllocator global(1000000);
    SlabAllocator slab(global, 0);
    
    for (uint32_t i = 0; i < 100000; ++i) {
        HashTuple t;
        t.key = static_cast<int32_t>(i);
        t.row_id = i;
        t.hash = static_cast<uint64_t>(i % PARTITION_NUM) << 61;
        slab.consume_tuple(t);
    }
    
    size_t total = 0;
    for (size_t p = 0; p < PARTITION_NUM; ++p) {
        total += slab.get_count(p);
    }
    REQUIRE(total == 100000);
}

// Additional edge case tests

TEST_CASE("Level3 merge with empty main partition") {
    GlobalAllocator global(100000);
    Level2BumpAllocator level2;
    void* large = global.allocate_large_chunk(0);
    level2.add_large_chunk(large);
    
    SmallChunk* c1 = level2.allocate_small_chunk();
    HashTuple* t = c1->allocate_tuple();
    t->key = 999;
    
    Level3BumpAllocator empty_main;
    Level3BumpAllocator other;
    other.add_small_chunk(c1);
    
    REQUIRE(empty_main.get_first() == nullptr);
    empty_main.merge(other);
    
    REQUIRE(empty_main.get_first() == c1);
    REQUIRE(empty_main.get_last() == c1);
    REQUIRE(other.get_first() == nullptr);
}

TEST_CASE("SlabAllocator with zero tuples consumed") {
    GlobalAllocator global(1000);
    SlabAllocator slab(global, 0);
    
    for (size_t p = 0; p < PARTITION_NUM; ++p) {
        REQUIRE(slab.get_count(p) == 0);
        REQUIRE(slab.get_level3(p).get_first() == nullptr);
    }
}

TEST_CASE("Multiple SlabAllocators thread isolation") {
    GlobalAllocator global(100000);
    SlabAllocator slab0(global, 0);
    SlabAllocator slab1(global, 1);
    
    HashTuple t0;
    t0.key = 10;
    t0.row_id = 0;
    t0.hash = 0x0000000000000000;
    slab0.consume_tuple(t0);
    
    HashTuple t1;
    t1.key = 20;
    t1.row_id = 1;
    t1.hash = 0x0000000000000000;
    slab1.consume_tuple(t1);
    
    REQUIRE(slab0.get_count(0) == 1);
    REQUIRE(slab1.get_count(0) == 1);
    
    SmallChunk* c0 = slab0.get_level3(0).get_first();
    SmallChunk* c1 = slab1.get_level3(0).get_first();
    REQUIRE(c0 != c1);
    
    HashTuple* tuple0 = reinterpret_cast<HashTuple*>(c0->tuple_area());
    HashTuple* tuple1 = reinterpret_cast<HashTuple*>(c1->tuple_area());
    REQUIRE(tuple0->key == 10);
    REQUIRE(tuple1->key == 20);
}

TEST_CASE("Tuple data correct after many allocations") {
    GlobalAllocator global(50000);
    SlabAllocator slab(global, 0);
    
    for (uint32_t i = 0; i < 10000; ++i) {
        HashTuple t;
        t.key = static_cast<int32_t>(i * 3);
        t.row_id = i;
        t.hash = static_cast<uint64_t>(i % PARTITION_NUM) << (64 - PARTITION_BITS);
        slab.consume_tuple(t);
    }
    
    std::vector<bool> seen(10000, false);
    for (size_t p = 0; p < PARTITION_NUM; ++p) {
        SmallChunk* chunk = slab.get_level3(p).get_first();
        while (chunk != nullptr) {
            HashTuple* tuples = reinterpret_cast<HashTuple*>(chunk->tuple_area());
            size_t num = chunk->used_bytes / sizeof(HashTuple);
            for (size_t i = 0; i < num; ++i) {
                uint32_t row = tuples[i].row_id;
                REQUIRE(row < 10000);
                REQUIRE(tuples[i].key == static_cast<int32_t>(row * 3));
                REQUIRE(seen[row] == false);
                seen[row] = true;
            }
            chunk = chunk->next;
        }
    }
    
    for (size_t i = 0; i < 10000; ++i) {
        REQUIRE(seen[i] == true);
    }
}
