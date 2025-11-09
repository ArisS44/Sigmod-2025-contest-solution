// hopscotch_unit_tests.cpp

#include "catch2/catch_test_macros.hpp"
#include "../include/HopscotchHash.hpp"
#include <string>
#include <vector>
#include <set>
#include <algorithm>

// -------------------------------------------------------------
// Basic structure tests
// -------------------------------------------------------------

TEST_CASE("Hopscotch - Table structure", "[hopscotch][structure]") {
    SECTION("Table initialized with correct size") {
        Hopscotch<int> hash(8);
        // Table should be size 8 (rounded to power of 2)
        REQUIRE(hash.size() == 0);
    }
    
    SECTION("Empty table") {
        Hopscotch<int> hash(8);
        REQUIRE(hash.size() == 0);
        
        // Should return nullptr for any key
        REQUIRE(hash.find(0) == nullptr);
        REQUIRE(hash.find(42) == nullptr);
        REQUIRE(hash.find(-1) == nullptr);
    }
}

// ----------------------------------------------------------------------------
// Basic insert and find tests
// ----------------------------------------------------------------------------

TEST_CASE("Hopscotch - Single insertion", "[hopscotch][basic]") {
    Hopscotch<int> hash(8);
    
    SECTION("Insert and find single element") {
        hash.insert(42, 100);
        
        auto* result = hash.find(42);
        REQUIRE(result != nullptr);
        REQUIRE(result->size() == 1);
        REQUIRE((*result)[0] == 100);
        REQUIRE(hash.size() == 1);
    }
    
    SECTION("Find non-existent element") {
        hash.insert(42, 100);
        REQUIRE(hash.find(43) == nullptr);
        REQUIRE(hash.find(0) == nullptr);
    }
    
    SECTION("Element placement in table") {
        // Insert multiple elements - they should be placed according to hash
        hash.insert(1, 10);
        hash.insert(2, 20);
        hash.insert(3, 30);
        
        // All should be findable
        REQUIRE(hash.find(1) != nullptr);
        REQUIRE(hash.find(2) != nullptr);
        REQUIRE(hash.find(3) != nullptr);
    }
}

TEST_CASE("Hopscotch - Multiple insertions", "[hopscotch][basic]") {
    Hopscotch<int> hash(16, 0.4f, 8); 
    SECTION("Insert different keys") {
        for (int i = 1; i <= 10; ++i) {
            hash.insert(i, i * 10);
        }
        
        REQUIRE(hash.size() == 10);
        
        // Verify all are findable
        for (int i = 1; i <= 10; ++i) {
            auto* result = hash.find(i);
            REQUIRE(result != nullptr);
            REQUIRE((*result)[0] == i * 10);
        }
    }
    
    SECTION("Insert with collisions") {
        // Insert many elements to force collisions and possible displacement
        for (int i = 0; i < 50; ++i) {
            hash.insert(i, i);
        }
        
        REQUIRE(hash.size() == 50);
        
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

TEST_CASE("Hopscotch - Multiple values for same key", "[hopscotch][mult_val]") {
    Hopscotch<int> hash(16, 0.4f, 12);  
    
    SECTION("Insert same key multiple times") {
        hash.insert(42, 0);
        hash.insert(42, 1);
        hash.insert(42, 2);
        
        REQUIRE(hash.size() == 1); // Still one unique key
        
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

        REQUIRE(hash.size() == 3);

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
        
        REQUIRE(hash.size() == 1);
        auto* result = hash.find(key);
        REQUIRE(result != nullptr);
        REQUIRE(result->size() == 1000);
    }
}

// ----------------------------------------------------------------------------
// Hopscotch-specific: Neighborhood operations
// ----------------------------------------------------------------------------

TEST_CASE("Hopscotch - Neighborhood operations", "[hopscotch][neighborhood]") {
    
    SECTION("Items placed within neighborhood") {
        // Setup: Small neighborhood to test placement
        Hopscotch<int> hash(16, 0.4f, 8); // H=8
        
        // Insert elements and verify they're findable
        // (Being findable proves they're within their neighborhood)
        for (int i = 0; i < 10; ++i) {
            hash.insert(i, i * 2);
        }
        
        REQUIRE(hash.size() == 10);
        
        for (int i = 0; i < 10; ++i) {
            auto* result = hash.find(i);
            REQUIRE(result != nullptr);
            REQUIRE((*result)[0] == i * 2);
        }
    }
    
    SECTION("Same key always goes to same neighborhood") {
        Hopscotch<int> hash(32, 0.4f, 16);  // H=16
        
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

TEST_CASE("Hopscotch - Different data types", "[hopscotch][types]") {
    
    SECTION("int32_t keys") {
        Hopscotch<int32_t> hash(16);
        
        hash.insert(42, 100);
        hash.insert(INT32_MAX, 200);
        hash.insert(INT32_MIN, 300);
        
        REQUIRE(hash.size() == 3);
        REQUIRE(hash.find(42) != nullptr);
        REQUIRE(hash.find(INT32_MAX) != nullptr);
        REQUIRE(hash.find(INT32_MIN) != nullptr);
    }
    
    SECTION("int64_t keys") {
        Hopscotch<int64_t> hash(16);
        
        int64_t large = 9223372036854775807LL; // INT64_MAX
        hash.insert(large, 1);
        hash.insert(0LL, 2);
        hash.insert(-large, 3);
        
        REQUIRE(hash.size() == 3);
        
        auto* r1 = hash.find(large);
        REQUIRE(r1 != nullptr);
        REQUIRE((*r1)[0] == 1);
    }
    
    SECTION("double keys (floating point)") {
        Hopscotch<double> hash(16);
        
        hash.insert(3.14, 1);
        hash.insert(2.71, 2);
        hash.insert(-1.414, 3);
        hash.insert(0.0, 4);
        
        REQUIRE(hash.size() == 4);
        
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

TEST_CASE("Hopscotch - String keys", "[hopscotch][string]") {
    using namespace std::string_literals;
    Hopscotch<std::string> hash(16);
    
    SECTION("Insert and find strings") {
        hash.insert("aris"s, 1);
        hash.insert("nikitas"s, 2);
        hash.insert("stelios"s, 3);
        
        REQUIRE(hash.size() == 3);
        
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

        REQUIRE(hash.size() == 4);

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

TEST_CASE("Hopscotch - Rehash on load factor", "[hopscotch][rehash]") {
    SECTION("Rehash triggered by load factor") {
        Hopscotch<int> hash(4, 0.5f, 8); // Small table, 0.5 load factor, H=8
        // Capacity = 4 (rounded to power of 2), threshold = 4 * 0.5 = 2
        
        size_t initial_capacity = hash.get_capacity();
        REQUIRE(initial_capacity == 4);
        
        // Insert 2 elements (should fit)
        hash.insert(1, 1);
        hash.insert(2, 2);
        REQUIRE(hash.size() == 2);
        REQUIRE(hash.get_capacity() == 4); // No rehash yet
        
        // 3rd insertion should trigger rehash
        hash.insert(3, 3);
        REQUIRE(hash.size() == 3);
        REQUIRE(hash.get_capacity() == 8); // Capacity doubled after rehash
        
        // All elements still findable
        for (int i = 1; i <= 3; ++i) {
            auto* result = hash.find(i);
            REQUIRE(result != nullptr);
            REQUIRE((*result)[0] == i);
        }
    }
    
    SECTION("Rehash keeps multi-values") {
        Hopscotch<int> hash(4, 0.5f, 8);  // H=8
        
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
// Displacement and neighborhood size tests
// ---------------------------------------------------------------------------

TEST_CASE("Hopscotch - Displacement", "[hopscotch][displacement]") {
    
    SECTION("Successful displacement within neighborhood") {
        // Setup: Small neighborhood, moderate load
        Hopscotch<int> hash(16, 0.4f, 8); // H=8
        
        // What we expect: Keys will be displaced within neighborhoods when needed but eventually
        // find spots because we're under load factor threshold and add max H
        // Trigger: Displacement succeeds without rehash
        for (int i = 0; i < 8; ++i) {
            hash.insert(i, i);
        }
        
        REQUIRE(hash.size() == 8);
        
        // Verify all keys are findable (displacements succeeded)
        for (int i = 0; i < 8; ++i) {
            auto* result = hash.find(i);
            REQUIRE(result != nullptr);
            REQUIRE((*result)[0] == i);
        }
    }
    
    SECTION("Minimum neighborhood (H=1) triggers rehashing - no displacement possible") {
        // Setup: H=1 means neighborhood is only the home slot itself
        // Point: With H=1, displacement is IMPOSSIBLE - any collision forces rehash
        // Even with high load factor, rehashing will occur frequently
        Hopscotch<int> hash(16, 0.9f, 1); // H=1: no displacement, only home slot
        
        size_t initial_capacity = hash.get_capacity();
        REQUIRE(initial_capacity == 16);
        
        // Load threshold = 16 * 0.9 = 14.4 (would theoretically allow up to 14 keys)
        // BUT: With H=1, there is NO displacement - any collision triggers rehash immediately
        // This demonstrates that H=1 causes frequent rehashing due to inability to displace
        for (int i = 0; i < 12; ++i) {
            hash.insert(i, i);
        }
        
        REQUIRE(hash.size() == 12);
        // Capacity almost certainly increased due to collisions (H=1 can't displace)
        REQUIRE(hash.get_capacity() >= initial_capacity);
        
        // All keys must be findable regardless of rehashing
        for (int i = 0; i < 12; ++i) {
            REQUIRE(hash.find(i) != nullptr);
        }
    }
    
    SECTION("Large neighborhood (H=32) handles collisions well") {
        // Setup: Larger neighborhood relative to table size
        // Point: With H=32 on capacity 128, displacement has significant flexibility
        Hopscotch<int> hash(128, 0.4f, 32); // H=32, capacity=128
        
        size_t initial_capacity = hash.get_capacity();
        REQUIRE(initial_capacity == 128);
        
        // What we expect: Insert keys that may collide. With H=32, displacement has
        // more room to find spots within neighborhood (32/128 = 25% of table)
        // Load threshold = 128 * 0.4 = 51.2, so we can insert 40 keys without load-factor rehash
        // Large H should usually handle displacement without triggering rehash (but not guaranteed)
        for (int i = 0; i < 40; ++i) {
            hash.insert(i, i);
        }
        
        REQUIRE(hash.size() == 40);
        // Capacity may stay same (displacement succeeded) or increase (displacement failed)
        REQUIRE(hash.get_capacity() >= initial_capacity);
        
        // All keys findable regardless of whether rehash occurred
        for (int i = 0; i < 40; ++i) {
            auto* result = hash.find(i);
            REQUIRE(result != nullptr);
            REQUIRE((*result)[0] == i);
        }
    }
    
    SECTION("Maximum neighborhood size (H=64)") {
        // Setup: Maximum H value (limited by uint64_t bitmap)
        // Point: Test boundary condition with largest possible neighborhood
        Hopscotch<int> hash(256, 0.4f, 64); // H=64 (max), capacity=256
        
        size_t initial_capacity = hash.get_capacity();
        REQUIRE(initial_capacity == 256);
        
        // What we expect: With H=64, algorithm has maximum flexibility for displacement
        // (64/256 = 25% of table can be searched per key)
        // Load threshold = 256 * 0.4 = 102.4, so we can insert 80 keys without load-factor rehash
        // Maximum H gives best chance of avoiding displacement-based rehash (but still possible)
        for (int i = 0; i < 80; ++i) {
            hash.insert(i, i);
        }
        
        REQUIRE(hash.size() == 80);
        // Capacity may stay same or increase depending on hash distribution
        REQUIRE(hash.get_capacity() >= initial_capacity);
        
        for (int i = 0; i < 80; ++i) {
            REQUIRE(hash.find(i) != nullptr);
        }
    }
}

// ----------------------------------------------------------------------------
// Rehash during rehash
// ----------------------------------------------------------------------------

TEST_CASE("Hopscotch - Rehash recursion", "[hopscotch][rehash]") {
    
    SECTION("Multiple consecutive rehashes handle large inserts") {
        // Setup: Start very small, low load factor
        // Point: Test that rehash can trigger multiple times in sequence as we insert many keys
        Hopscotch<int> hash(2, 0.5f, 16); // Threshold = 2 * 0.5 = 1.0, H=16
        
        size_t initial_capacity = hash.get_capacity();
        REQUIRE(initial_capacity == 2);
        
        // What we expect: Inserting 200 keys will trigger many rehashes
        // (2 -> 4 -> 8 -> 16 -> 32 -> 64 -> 128 -> 256 -> 512 capacity)
        // Trigger: Load factor exceeded repeatedly as we insert
        // Why: Each rehash doubles capacity, raising threshold, but we keep inserting
        for (int i = 0; i < 200; ++i) {
            hash.insert(i, i);
        }
        
        REQUIRE(hash.size() == 200);
        REQUIRE(hash.get_capacity() > initial_capacity); // Capacity grew significantly
        REQUIRE(hash.get_capacity() >= 512); // Should be at least 512 for 200 keys with 0.5 load
        
        // Spot-check correctness after many rehashes
        REQUIRE(hash.find(0) != nullptr);
        REQUIRE(hash.find(100) != nullptr);
        REQUIRE(hash.find(199) != nullptr);
        REQUIRE(hash.find(200) == nullptr); // Never inserted
    }
}

// ----------------------------------------------------------------------------
// Edge cases (negative numbers, zero, boundaries)
// ----------------------------------------------------------------------------

TEST_CASE("Hopscotch - Edge cases", "[hopscotch][edge]") {
    
    SECTION("Negative keys") {

        Hopscotch<int> hash(16, 0.4f, 10);  // H=10
        
        hash.insert(-1, 1);
        hash.insert(-100, 2);
        hash.insert(-999, 3);

        REQUIRE(hash.size() == 3);

        REQUIRE(hash.find(-1) != nullptr);
        REQUIRE(hash.find(-100) != nullptr);
        REQUIRE(hash.find(-999) != nullptr);
    }
    
    SECTION("Zero key and boundary values") {
        // Point: Zero is a valid key and should work like any other
        Hopscotch<int> hash(8, 0.4f, 6);  // H=6
        
        hash.insert(0, 100);
        hash.insert(0, 200); // Duplicate value for key 0
        
        auto* result = hash.find(0);
        REQUIRE(result != nullptr);
        REQUIRE(result->size() == 2);
        
        // Mix of zero, positive, and negative
        hash.insert(1, 10);
        hash.insert(-1, 20);
        
        REQUIRE(hash.size() == 3);
    }
    
    SECTION("All negative keys with collisions") {
        // Point: Test that negative keys don't cause issues during displacement
        Hopscotch<int> hash(4, 0.7f, 8);  // H=8
        
        // Insert many negative keys to force displacement and potential rehash
        for (int i = -50; i < 0; ++i) {
            hash.insert(i, -i); // Use positive row index
        }
        
        REQUIRE(hash.size() == 50);
        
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

TEST_CASE("Hopscotch - Stress test", "[hopscotch][stress]") {
    
    SECTION("Large number of unique keys with some duplicates") {
        Hopscotch<int> hash(32, 0.4f, 16);  // H=16 for stress test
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
        
        REQUIRE(hash.size() == N);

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
