// cuckoo_unit_tests.cpp

#include "catch2/catch_test_macros.hpp"
#include "../include/CuckooHash.hpp"
#include <string>
#include <vector>
#include <set>
#include <algorithm>

// -------------------------------------------------------------
// Helper function tests
// -------------------------------------------------------------

TEST_CASE("CuckooHash - next_pow helper", "[cuckoo][helpers]") {
    
    SECTION("Small values round up correctly") {
        CuckooHash<int> hash1(1);
        REQUIRE(hash1.total_capacity() == 4);  // 1->2, both tables = 2*2 = 4
        
        CuckooHash<int> hash2(2);
        REQUIRE(hash2.total_capacity() == 4);  // 2 stays 2, both = 4
        
        CuckooHash<int> hash3(3);
        REQUIRE(hash3.total_capacity() == 8);  // 3->4, both = 8
        
        CuckooHash<int> hash4(4);
        REQUIRE(hash4.total_capacity() == 8);  // 4 stays 4, both = 8
        
        CuckooHash<int> hash5(5);
        REQUIRE(hash5.total_capacity() == 16);  // 5->8, both = 16
        
        CuckooHash<int> hash7(7);
        REQUIRE(hash7.total_capacity() == 16);  // 7->8, both = 16
    }
    
    SECTION("Power of 2 values stay the same") {
        CuckooHash<int> hash8(8);
        REQUIRE(hash8.total_capacity() == 16);  // 8 * 2 tables
        
        CuckooHash<int> hash16(16);
        REQUIRE(hash16.total_capacity() == 32);  // 16 * 2 tables
        
        CuckooHash<int> hash64(64);
        REQUIRE(hash64.total_capacity() == 128);  // 64 * 2 tables
        
        CuckooHash<int> hash1024(1024);
        REQUIRE(hash1024.total_capacity() == 2048);  // 1024 * 2 tables
    }
    
    SECTION("Non-power of 2 values round up") {
        CuckooHash<int> hash(100);
        REQUIRE(hash.total_capacity() == 256);  // 100->128, *2 = 256
        
        CuckooHash<int> hash2(500);
        REQUIRE(hash2.total_capacity() == 1024);  // 500->512, *2 = 1024
        
        CuckooHash<int> hash3(1000);
        REQUIRE(hash3.total_capacity() == 2048);  // 1000->1024, *2 = 2048
        
        CuckooHash<int> hash4(1500);
        REQUIRE(hash4.total_capacity() == 4096);  // 1500->2048, *2 = 4096
    }
    
    SECTION("Edge cases") {
        CuckooHash<int> hash0(0);
        REQUIRE(hash0.total_capacity() == 4);  // 0->2 (min), *2 = 4
        
        CuckooHash<int> hash_large(10000);
        REQUIRE(hash_large.total_capacity() == 32768);  // 10000->16384, *2
    }
}

TEST_CASE("CuckooHash - Two tables structure", "[cuckoo][structure]") {
    SECTION("Both tables initialized with same size") {
        CuckooHash<int> hash(8);
        // Each table should be size 8, total 16
        REQUIRE(hash.total_capacity() == 16);
    }
    
    SECTION("Empty tables") {
        CuckooHash<int> hash(8);
        REQUIRE(hash.unique_size() == 0);
        REQUIRE(hash.total_capacity() == 16);
        
        // Should return nullptr for any key
        REQUIRE(hash.find(0) == nullptr);
        REQUIRE(hash.find(42) == nullptr);
        REQUIRE(hash.find(-1) == nullptr);
    }
}

// ----------------------------------------------------------------------------
// Basic insert and find tests
// ----------------------------------------------------------------------------

TEST_CASE("CuckooHash - Single insertion", "[cuckoo][basic]") {
    CuckooHash<int> hash(8);
    
    SECTION("Insert and find single element") {
        hash.insert(42, 100);
        
        auto* result = hash.find(42);
        REQUIRE(result != nullptr);
        REQUIRE(result->size() == 1);
        REQUIRE((*result)[0] == 100);
        REQUIRE(hash.unique_size() == 1);
    }
    
    SECTION("Find non-existent element") {
        hash.insert(42, 100);
        REQUIRE(hash.find(43) == nullptr);
        REQUIRE(hash.find(0) == nullptr);
    }
    
    SECTION("Element can be in either table") {
        // Insert multiple elements - they should distribute across both tables
        hash.insert(1, 10);
        hash.insert(2, 20);
        hash.insert(3, 30);
        
        // All should be findable regardless of which table they're in
        REQUIRE(hash.find(1) != nullptr);
        REQUIRE(hash.find(2) != nullptr);
        REQUIRE(hash.find(3) != nullptr);
    }
}

TEST_CASE("CuckooHash - Multiple insertions", "[cuckoo][basic]") {
    CuckooHash<int> hash(16);
    
    SECTION("Insert different keys") {
        for (int i = 1; i <= 10; ++i) {
            hash.insert(i, i * 10);
        }
        
        REQUIRE(hash.unique_size() == 10);
        
        // Verify all are findable
        for (int i = 1; i <= 10; ++i) {
            auto* result = hash.find(i);
            REQUIRE(result != nullptr);
            REQUIRE((*result)[0] == i * 10);
        }
    }
    
    SECTION("Insert with collisions") {
        // Insert many elements to force use of both tables and kickouts
        for (int i = 0; i < 50; ++i) {
            hash.insert(i, i);
        }
        
        REQUIRE(hash.unique_size() == 50);
        
        // All should still be findable
        for (int i = 0; i < 50; ++i) {
            auto* result = hash.find(i);
            REQUIRE(result != nullptr);
            REQUIRE((*result)[0] == i);
        }
    }
}

// ----------------------------------------------------------------------------
// Multi-value tests (same key, different row indices)
// ----------------------------------------------------------------------------

TEST_CASE("CuckooHash - Multiple values for same key", "[cuckoo][mult_val]") {
    CuckooHash<int> hash(16);
    
    SECTION("Insert same key multiple times") {
        hash.insert(42, 0);
        hash.insert(42, 1);
        hash.insert(42, 2);
        
        REQUIRE(hash.unique_size() == 1); // Still one unique key
        
        auto* result = hash.find(42);
        REQUIRE(result != nullptr);
        REQUIRE(result->size() == 3);
        
        // Verify all values are present
        std::vector<size_t> expected = {0, 1, 2};
        std::vector<size_t> actual = *result;
        std::sort(actual.begin(), actual.end());
        REQUIRE(actual == expected);
    }
    
    SECTION("Multiple keys with multiple values each") {
        hash.insert(1, 10);
        hash.insert(1, 11);
        hash.insert(2, 20);
        hash.insert(2, 21);
        hash.insert(2, 22);
        hash.insert(3, 30);

        REQUIRE(hash.unique_size() == 3);

        auto* r1 = hash.find(1);
        auto* r2 = hash.find(2);
        auto* r3 = hash.find(3);
        
        REQUIRE(r1->size() == 2);
        REQUIRE(r2->size() == 3);
        REQUIRE(r3->size() == 1);
    }
    
    SECTION("Many duplicates for single key") {
        const int key = 100;
        for (size_t i = 0; i < 1000; ++i) {
            hash.insert(key, i);
        }
        
        REQUIRE(hash.unique_size() == 1);
        auto* result = hash.find(key);
        REQUIRE(result != nullptr);
        REQUIRE(result->size() == 1000);
    }
}

// ----------------------------------------------------------------------------
// Hash function tests (h1 and h2 must be different)
// ----------------------------------------------------------------------------

TEST_CASE("CuckooHash - Hash function independence", "[cuckoo][hash]") {
    CuckooHash<int> hash(32);
    
    SECTION("h1 and h2 provide two positions per key") {
        // Insert elements and verify they can be found
        // (The fact that find works proves h1 and h2 are consistent)
        for (int i = 0; i < 20; ++i) {
            hash.insert(i, i * 2);
        }
        
        REQUIRE(hash.unique_size() == 20);
        
        for (int i = 0; i < 20; ++i) {
            auto* result = hash.find(i);
            REQUIRE(result != nullptr);
            REQUIRE((*result)[0] == i * 2);
        }
    }
    
    SECTION("Same key always goes to same locations") {
        hash.insert(42, 1);
        auto* first = hash.find(42);
        
        hash.insert(42, 2);
        auto* second = hash.find(42);
        
        // Should be same bucket (pointer equality)
        REQUIRE(first == second);
        REQUIRE(second->size() == 2);
    }
}

// ----------------------------------------------------------------------------
// Different data types (template works for all join key types - execute.cpp)
// ----------------------------------------------------------------------------

TEST_CASE("CuckooHash - Different data types", "[cuckoo][types]") {
    
    SECTION("int32_t keys") {
        CuckooHash<int32_t> hash(16);
        
        hash.insert(42, 100);
        hash.insert(INT32_MAX, 200);
        hash.insert(INT32_MIN, 300);
        
        REQUIRE(hash.unique_size() == 3);
        REQUIRE(hash.find(42) != nullptr);
        REQUIRE(hash.find(INT32_MAX) != nullptr);
        REQUIRE(hash.find(INT32_MIN) != nullptr);
    }
    
    SECTION("int64_t keys") {
        CuckooHash<int64_t> hash(16);
        
        int64_t large = 9223372036854775807LL; // INT64_MAX
        hash.insert(large, 1);
        hash.insert(0LL, 2);
        hash.insert(-large, 3);
        
        REQUIRE(hash.unique_size() == 3);
        
        auto* r1 = hash.find(large);
        REQUIRE(r1 != nullptr);
        REQUIRE((*r1)[0] == 1);
    }
    
    SECTION("double keys (floating point)") {
        CuckooHash<double> hash(16);
        
        hash.insert(3.14, 1);
        hash.insert(2.71, 2);
        hash.insert(-1.414, 3);
        hash.insert(0.0, 4);
        
        REQUIRE(hash.unique_size() == 4);
        
        // Exact lookup works for these specific values
        REQUIRE(hash.find(3.14) != nullptr);
        REQUIRE(hash.find(2.71) != nullptr);
        REQUIRE(hash.find(-1.414) != nullptr);
        REQUIRE(hash.find(0.0) != nullptr);
    }
}

// ----------------------------------------------------------------------------
// String key tests - Different data types - second part
// ----------------------------------------------------------------------------

TEST_CASE("CuckooHash - String keys", "[cuckoo][string]") {
    using namespace std::string_literals;
    CuckooHash<std::string> hash(16);
    
    SECTION("Insert and find strings") {
        hash.insert("aris"s, 1);
        hash.insert("nikitas"s, 2);
        hash.insert("stelios"s, 3);
        
        REQUIRE(hash.unique_size() == 3);
        
        auto* r1 = hash.find("aris"s);
        auto* r2 = hash.find("nikitas"s);
        auto* r3 = hash.find("stelios"s);
        
        REQUIRE(r1 != nullptr);
        REQUIRE(r2 != nullptr);
        REQUIRE(r3 != nullptr);
        
        REQUIRE((*r1)[0] == 1);
        REQUIRE((*r2)[0] == 2);
        REQUIRE((*r3)[0] == 3);
    }
    
    SECTION("Empty string") {
        hash.insert(""s, 100);
        auto* result = hash.find(""s);
        REQUIRE(result != nullptr);
        REQUIRE((*result)[0] == 100);
    }
    
    SECTION("Almost identical strings (so as to see hash distribution)") {
        hash.insert("leancoders1"s, 1);
        hash.insert("leancoders2"s, 2);
        hash.insert("leancoders3"s, 3);
        hash.insert("leancoders4"s, 4);

        REQUIRE(hash.unique_size() == 4);

        // All should be findable
        for (int i = 1; i <= 4; ++i) {
            auto* result = hash.find("leancoders" + std::to_string(i));
            REQUIRE(result != nullptr);
            REQUIRE((*result)[0] == i);
        }
    }
}

// ---------------------------------------------------------------------------
// Rehash
// ---------------------------------------------------------------------------

TEST_CASE("CuckooHash - Rehash on load factor", "[cuckoo][rehash]") {
    SECTION("Rehash triggered by load factor") {
        CuckooHash<int> hash(4, 0.5f); // Small table, 0.5 load factor
        // Total capacity = 4*2 = 8, so we need 4 unique keys to reach 0.5 load
        
        size_t initial_cap = hash.total_capacity();
        REQUIRE(initial_cap == 8);
        
        // Insert 4 elements (should fit)
        hash.insert(1, 1);
        hash.insert(2, 2);
        hash.insert(3, 3);
        hash.insert(4, 4);
        REQUIRE(hash.unique_size() == 4);
        
        // 5th insertion should trigger rehash
        hash.insert(5, 5);
        REQUIRE(hash.unique_size() == 5);
        REQUIRE(hash.total_capacity() > initial_cap);
        REQUIRE(hash.total_capacity() == 16); // Doubled: 8->16
        
        // All elements still findable
        for (int i = 1; i <= 5; ++i) {
            auto* result = hash.find(i);
            REQUIRE(result != nullptr);
            REQUIRE((*result)[0] == i);
        }
    }
    
    SECTION("Rehash keeps multi-values") {
        CuckooHash<int> hash(4, 0.5f);
        
        // Insert with duplicates
        hash.insert(1, 10);
        hash.insert(1, 11);
        hash.insert(2, 20);
        hash.insert(2, 21);
        
        // Force rehash by inserting more
        for (int i = 3; i < 10; ++i) {
            hash.insert(i, i * 10);
        }
        
        // Verify multi-values preserved after rehash
        auto* r1 = hash.find(1);
        REQUIRE(r1 != nullptr);
        REQUIRE(r1->size() == 2);
        
        std::vector<size_t> expected = {10, 11};
        std::vector<size_t> actual = *r1;
        std::sort(actual.begin(), actual.end()); // order may vary so sort
        REQUIRE(actual == expected);
    }
}

// ---------------------------------------------------------------------------
// Kickout and cycles
// ---------------------------------------------------------------------------

TEST_CASE("CuckooHash - Kick-out", "[cuckoo][kickout]") {
    
    SECTION("Successful kick-out chain without rehash") {
        // Setup: Small table (8 buckets per table = 16 total), default load factor 0.6
        // Threshold: 16 * 0.6 = 9.6, so rehash triggers at 10th unique key
        // We insert 8 keys, staying below threshold
        CuckooHash<int> hash(8);
        
        // What we expect: Keys will kick each other between tables but eventually
        // find spots because we're under load factor threshold (8 < 9.6)
        // Trigger: Neither load factor nor max_kicks should cause rehash
        for (int i = 0; i < 8; ++i) {
            hash.insert(i, i);
        }
        
        REQUIRE(hash.unique_size() == 8);
        REQUIRE(hash.total_capacity() == 16); // No rehash occurred
        
        // Verify all keys are findable (kick-outs succeeded)
        for (int i = 0; i < 8; ++i) {
            auto* result = hash.find(i);
            REQUIRE(result != nullptr);
            REQUIRE((*result)[0] == i);
        }
    }
    
    SECTION("max_kicks exceeded triggers rehash") {
        // Setup: Very small table (2 buckets per table = 4 total) with high load factor (0.95)
        // and LOW max_kicks (only 5 kicks allowed)
        // Threshold: 4 * 0.95 = 3.8, so load factor allows up to 3 keys before rehash
        CuckooHash<int> hash(2, 0.95f, 5);
        
        REQUIRE(hash.get_max_kicks() == 5);
        size_t initial_cap = hash.total_capacity();
        
        // What we expect: With only 4 buckets and sequential keys, collisions are going to happen.
        // Even though load factor allows 3 keys, the kick-out chain will exceed max_kicks
        // before finding a spot, forcing a rehash.
        // Trigger: max_kicks exceeded during kick-out loop (not load factor)
        for (int i = 0; i < 10; ++i) {
            hash.insert(i, i);
        }
        
        REQUIRE(hash.unique_size() == 10);
        // Capacity should have grown due to max_kicks-triggered rehashes
        REQUIRE(hash.total_capacity() > initial_cap);
        
        // Verify correctness: all keys findable despite multiple rehashes
        for (int i = 0; i < 10; ++i) {
            REQUIRE(hash.find(i) != nullptr);
        }
    }
    
    SECTION("Default max_kicks (512) allows many kick-outs before rehash") {
        // Setup: Medium table with default max_kicks=512
        // Point: Show that with reasonable max_kicks, kick-outs succeed without hitting limit
        CuckooHash<int> hash(16); // 32 total buckets, threshold = 32 * 0.6 = 19.2
        
        REQUIRE(hash.get_max_kicks() == 512); // Verify default
        
        // What we expect: Insert 19 keys (just under threshold). With 512 max_kicks,
        // any kick chains should resolve without exceeding limit.
        // Trigger: No rehash expected (under load factor, kicks succeed)
        for (int i = 0; i < 19; ++i) {
            hash.insert(i, i);
        }
        
        REQUIRE(hash.unique_size() == 19);
        REQUIRE(hash.total_capacity() == 32); // No rehash
        
        // 20th key exceeds load factor → rehash triggered by load factor, not max_kicks
        hash.insert(19, 19);
        REQUIRE(hash.unique_size() == 20);
        REQUIRE(hash.total_capacity() == 64); // Doubled
    }
    
    SECTION("Extreme case: max_kicks=1 forces frequent rehashes") {
        // Setup: Only 1 kick allowed, small table
        // Point: Demonstrate that very low max_kicks makes rehashes happen often
        CuckooHash<int> hash(4, 0.8f, 1); // 8 buckets total, threshold = 6.4, max_kicks=1
        
        REQUIRE(hash.get_max_kicks() == 1);
        size_t initial_cap = hash.total_capacity();
        
        // What we expect: Even with space available, if any insertion requires >1 kick,
        // it immediately triggers rehash. This tests robustness of rehash logic.
        // Trigger: max_kicks exceeded frequently (after just 1 kick attempt)
        // Why: Very restrictive kick limit forces early rehashes
        for (int i = 0; i < 10; ++i) {
            hash.insert(i, i);
        }
        
        REQUIRE(hash.unique_size() == 10);
        // Capacity likely grew multiple times due to frequent max_kicks triggers
        REQUIRE(hash.total_capacity() > initial_cap);
        
        // Despite aggressive rehashing, all keys are correct
        for (int i = 0; i < 10; ++i) {
            auto* result = hash.find(i);
            REQUIRE(result != nullptr);
            REQUIRE((*result)[0] == i);
        }
    }
}

// ----------------------------------------------------------------------------
// Rehash during rehash
// ----------------------------------------------------------------------------

TEST_CASE("CuckooHash - Rehash recursion", "[cuckoo][rehash]") {
    
    SECTION("Multiple consecutive rehashes handle large inserts") {
        // Setup: Start very small (2 buckets per table = 4 total), low load factor
        // Point: Test that rehash can trigger multiple times in sequence as we insert many keys
        CuckooHash<int> hash(2, 0.5f); // Threshold = 4 * 0.5 = 2.0
        
        size_t initial_cap = hash.total_capacity();
        REQUIRE(initial_cap == 4);
        
        // What we expect: Inserting 200 keys will trigger many rehashes
        // (2 -> 4 -> 8 -> 16 -> 32 -> 64 -> 128 -> 256 -> 512 capacity)
        // Trigger: Load factor exceeded repeatedly as we insert
        // Why: Each rehash doubles capacity, raising threshold, but we keep inserting
        for (int i = 0; i < 200; ++i) {
            hash.insert(i, i);
        }
        
        REQUIRE(hash.unique_size() == 200);
        REQUIRE(hash.total_capacity() > initial_cap); // Grew significantly
        
        // Spot-check correctness after many rehashes
        REQUIRE(hash.find(0) != nullptr);
        REQUIRE(hash.find(100) != nullptr);
        REQUIRE(hash.find(199) != nullptr);
        REQUIRE(hash.find(200) == nullptr); // Never inserted
    }
    
    SECTION("insert_bulk can trigger rehash during rehash (recursion)") {
        // Setup: Small table, high load factor (allows denser packing)
        // Point: When rehashing, insert_bulk may itself hit max_kicks and recurse
        // This tests the mutual recursion: rehash_to → insert_bulk → rehash_to → ...
        CuckooHash<int> hash(2, 0.8f, 10); // 4 buckets, threshold=3.2, low max_kicks
        
        // What we expect: As we insert, first rehash triggered by load factor.
        // During rehash (via insert_bulk), if kick chains exceed 10, insert_bulk
        // calls rehash_to again (recursion). With 500 inserts, this may happen.
        // Trigger: Mix of load factor (initial) and max_kicks (during insert_bulk)
        // Why: Rehashing reinserts keys; with low max_kicks, some reinserts
        // may fail and trigger another rehash mid-rehash
        for (int i = 0; i < 500; ++i) {
            hash.insert(i, i);
        }
        
        REQUIRE(hash.unique_size() == 500);
        
        // Verify correctness: despite complex recursion, all keys are present
        for (int i = 0; i < 500; i += 50) {
            REQUIRE(hash.find(i) != nullptr);
        }
    }
}

// ----------------------------------------------------------------------------
// Edge cases (negative numbers, zero, boundaries)
// ----------------------------------------------------------------------------

TEST_CASE("CuckooHash - Edge cases", "[cuckoo][edge]") {
    
    SECTION("Negative keys") {

        CuckooHash<int> hash(16);
        
        hash.insert(-1, 1);
        hash.insert(-100, 2);
        hash.insert(-999, 3);

        REQUIRE(hash.unique_size() == 3);

        REQUIRE(hash.find(-1) != nullptr);
        REQUIRE(hash.find(-100) != nullptr);
        REQUIRE(hash.find(-999) != nullptr);
    }
    
    SECTION("Zero key and boundary values") {
        // Point: Zero is a valid key and should work like any other
        CuckooHash<int> hash(8);
        
        hash.insert(0, 100);
        hash.insert(0, 200); // Duplicate value for key 0
        
        auto* result = hash.find(0);
        REQUIRE(result != nullptr);
        REQUIRE(result->size() == 2);
        
        // Mix of zero, positive, and negative
        hash.insert(1, 10);
        hash.insert(-1, 20);
        
        REQUIRE(hash.unique_size() == 3);
    }
    
    SECTION("All negative keys with collisions") {
        // Point: Test that negative keys don't cause issues during kick-outs
        CuckooHash<int> hash(4, 0.7f);
        
        // Insert many negative keys to force kicks and potential rehash
        for (int i = -50; i < 0; ++i) {
            hash.insert(i, -i); // Use positive row index
        }
        
        REQUIRE(hash.unique_size() == 50);
        
        // Verify random negative keys
        REQUIRE(hash.find(-25) != nullptr);
        REQUIRE(hash.find(-1) != nullptr);
        REQUIRE(hash.find(-50) != nullptr);
        REQUIRE(hash.find(0) == nullptr); // Not inserted
    }
}

// ----------------------------------------------------------------------------
// Stress test (large scale, mixed unique/duplicate keys)
// ----------------------------------------------------------------------------

TEST_CASE("CuckooHash - Stress test", "[cuckoo][stress]") {
    
    SECTION("Large number of unique keys with some duplicates") {
        CuckooHash<int> hash(32);
        int N = 10000;
        
        // What we expect: Insert 10,000 unique keys, each with 1-3 row indices
        // This tests: many rehashes, consistent behavior at scale, multi-value handling
        // Trigger: Load factor will trigger multiple rehashes (32 → 64 → 128 → ... → 16384+)
        for (int i = 0; i < N; ++i) {
            hash.insert(i, i * 2);      // First value, every key gets this
            
            // Every third key gets a second value
            if (i % 3 == 0) {
                hash.insert(i, i * 2 + 1); 
            }
            // Every seventh key gets a third value
            if (i % 7 == 0) {
                hash.insert(i, i * 2 + 2);
            }
        }
        
        REQUIRE(hash.unique_size() == N);

        // Verify some random keys
        for (int i = 0; i < N; i += 1000) {
            auto* result = hash.find(i);
            REQUIRE(result != nullptr);

            // Build expected set of values with same logic with mod
            std::set<size_t> expected;
            expected.insert(i * 2);
            if (i % 3 == 0) expected.insert(i * 2 + 1); 
            if (i % 7 == 0) expected.insert(i * 2 + 2);

            // Convert result vector to set for comparison
            std::set<size_t> actual(result->begin(), result->end());
            REQUIRE(actual == expected);
        }
        
        // Verify non-existent keys return nullptr
        REQUIRE(hash.find(N) == nullptr);
        REQUIRE(hash.find(N + 1000) == nullptr);
    }
}