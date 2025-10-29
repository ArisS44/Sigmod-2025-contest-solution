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