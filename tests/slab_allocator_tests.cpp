// Tests for 3-level Slab Allocator
#include <catch2/catch_test_macros.hpp>
#include "../include/slab_allocator.hpp"
#include "../include/Unchained.hpp"
#include <vector>

using namespace Contest;

// SmallChunk tests

TEST_CASE("SmallChunk allocation and tuple storage") {
    GlobalAllocator global(100000);
    Level2BumpAllocator level2;
    void* large = global.allocate_large_chunk(0);
    level2.add_large_chunk(large);
    
    SmallChunk* chunk = level2.allocate_small_chunk();
    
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
    GlobalAllocator alloc(100);
    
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
    
    HashTuple t0;
    t0.key = 1;
    t0.row_id = 0;
    t0.hash = 0x0000000000000000;  // partition 0
    slab.consume_tuple(t0);
    
    HashTuple t7;
    t7.key = 2;
    t7.row_id = 1;
    t7.hash = 0xE000000000000000;  // partition 7
    slab.consume_tuple(t7);
    
    HashTuple t3;
    t3.key = 3;
    t3.row_id = 2;
    t3.hash = 0x6000000000000000;  // partition 3
    slab.consume_tuple(t3);
    
    REQUIRE(slab.get_count(0) == 1);
    REQUIRE(slab.get_count(3) == 1);
    REQUIRE(slab.get_count(7) == 1);
    REQUIRE(slab.get_count(1) == 0);
    
    for (size_t p = 0; p < PARTITION_NUM; ++p) {
        HashTuple t;
        t.key = static_cast<int32_t>(p + 10);
        t.row_id = static_cast<uint32_t>(p);
        t.hash = static_cast<uint64_t>(p) << 61;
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
