// unchained_tests.cpp

#include "catch2/catch_test_macros.hpp"
#include "../include/Unchained.hpp"

using namespace Contest;

TEST_CASE("Empty hash table") {
    UnchainedHashtable ht;
    std::vector<HashTuple> empty;
    ht.build(empty);
    
    std::vector<uint32_t> results;
    ht.probe(42, results);
    REQUIRE(results.empty());
}

TEST_CASE("Single tuple insert and probe") {
    UnchainedHashtable ht;
    std::vector<HashTuple> tuples;
    tuples.push_back({0, 100, 5});  // hash=0 (will be computed in build), key=100, row_id=5
    ht.build(tuples);
    
    std::vector<uint32_t> results;
    ht.probe(100, results);
    REQUIRE(results.size() == 1);
    REQUIRE(results[0] == 5);
}

TEST_CASE("Probe key that doesn't exist") {
    UnchainedHashtable ht;
    std::vector<HashTuple> tuples;
    tuples.push_back({0, 10, 0});
    tuples.push_back({0, 20, 1});
    ht.build(tuples);
    
    std::vector<uint32_t> results;
    ht.probe(999, results);  // Key not present
    REQUIRE(results.empty());
}

TEST_CASE("Multiple distinct keys") {
    UnchainedHashtable ht;
    std::vector<HashTuple> tuples;
    for (int i = 0; i < 20; ++i) {
        tuples.push_back({0, i * 10, static_cast<uint32_t>(i)});
    }
    ht.build(tuples);
    
    for (int i = 0; i < 20; ++i) {
        std::vector<uint32_t> results;
        ht.probe(i * 10, results);
        REQUIRE(results.size() == 1);
        REQUIRE(results[0] == static_cast<uint32_t>(i));
    }
}

TEST_CASE("Rebuild hash table") { // build 2 times using the same instance
    UnchainedHashtable ht;
    
    // first build
    std::vector<HashTuple> tuples1;
    tuples1.push_back({0, 100, 1});
    ht.build(tuples1);
    
    std::vector<uint32_t> results;
    ht.probe(100, results);
    REQUIRE(results.size() == 1);
    REQUIRE(results[0] == 1);
    
    // second build with different tuples
    std::vector<HashTuple> tuples2;
    tuples2.push_back({0, 200, 2});
    tuples2.push_back({0, 300, 3});
    ht.build(tuples2);
    
    // old key should not exist
    results.clear();
    ht.probe(100, results);
    REQUIRE(results.empty());
    
    // new keys should exist
    results.clear();
    ht.probe(200, results);
    REQUIRE(results.size() == 1);
    REQUIRE(results[0] == 2);
}

TEST_CASE("Large table") {
    UnchainedHashtable ht;
    std::vector<HashTuple> tuples;
    for (int i = 0; i < 1000; ++i) {
        tuples.push_back({0, i, static_cast<uint32_t>(i* 2)});
    }
    ht.build(tuples);
    
    // probe random keys
    std::vector<uint32_t> results;
    ht.probe(0, results);
    REQUIRE(results.size() == 1);
    REQUIRE(results[0] == 0);
    
    results.clear();
    ht.probe(500, results);
    REQUIRE(results.size() == 1);
    REQUIRE(results[0] == 1000);
    
    results.clear();
    ht.probe(999, results);
    REQUIRE(results.size() == 1);
    REQUIRE(results[0] == 1998);
}

TEST_CASE("Negative keys") {
    UnchainedHashtable ht;
    std::vector<HashTuple> tuples;
    tuples.push_back({0, -10, 1});
    tuples.push_back({0, -20, 2});
    tuples.push_back({0, 0, 3});
    tuples.push_back({0, 10, 4});
    ht.build(tuples);
    
    std::vector<uint32_t> results;
    ht.probe(-10, results);
    REQUIRE(results.size() == 1);
    REQUIRE(results[0] == 1);
    
    results.clear();
    ht.probe(-20, results);
    REQUIRE(results.size() == 1);
    REQUIRE(results[0] == 2);
}

// some keys unique, some keys have duplicates
TEST_CASE("Mixed keys with duplicates") {
    UnchainedHashtable ht;
    std::vector<HashTuple> tuples;
    tuples.push_back({0, 10, 1});
    tuples.push_back({0, 20, 2});
    tuples.push_back({0, 10, 3});
    tuples.push_back({0, 30, 4});
    tuples.push_back({0, 20, 5});
    ht.build(tuples);
    
    std::vector<uint32_t> results;
    ht.probe(10, results);
    REQUIRE(results.size() == 2);
    // check for correct row_ids (order may vary)
    REQUIRE(((results[0] == 1 && results[1]== 3) || (results[0] == 3 && results[1]== 1)));
    
    results.clear();
    ht.probe(20, results);
    REQUIRE(results.size() == 2);
    REQUIRE(((results[0] == 2 && results[1]== 5) || (results[0] == 5 && results[1]== 2)));  
    
    results.clear();
    ht.probe(30, results);
    REQUIRE(results.size() == 1);
    REQUIRE(results[0] == 4);
}