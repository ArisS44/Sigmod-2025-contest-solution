// Tests for parallel build (build_parallel)
#include <catch2/catch_test_macros.hpp>
#include "../include/Unchained.hpp"
#include "../include/tuple_collector.hpp"

using namespace Contest;

// Helper function to create a test column with sequential int32 values
column_t make_test_column(size_t num_rows) {
    column_t col;
    for(size_t i=0; i<num_rows; ++i) {
        col.push_back(value_t(static_cast<int32_t>(i)));
    }
    return col;
}

TEST_CASE("build_parallel with empty collected tuples") {
    UnchainedHashtable ht;
    CollectedTuples empty;
    empty.total_tuples = 0;
    for (size_t p = 0; p < PARTITION_NUM; ++p) {
        empty.partitions[p].first_chunk = nullptr;
        empty.partitions[p].tuple_count = 0;
    }
    
    ht.build_parallel(empty);
    
    std::vector<uint32_t> results;
    ht.probe(42, results);
    REQUIRE(results.empty());
}

TEST_CASE("build_parallel with small dataset") {
    size_t num_rows = 100;
    GlobalAllocator global(num_rows);
    Slabs slabs = create_slabs(global);
    column_t col = make_test_column(num_rows);
    collect_tuples_parallel(slabs, col, num_rows);
    CollectedTuples collected = merge_partitions(slabs);
    
    UnchainedHashtable ht;
    ht.build_parallel(collected);
    
    // Probe for each key
    for (size_t i=0; i<num_rows; ++i) {
        std::vector<uint32_t> results;
        ht.probe(static_cast<int32_t>(i), results);
        REQUIRE(results.size() == 1);
        REQUIRE(results[0] == static_cast<uint32_t>(i));
    }
}

TEST_CASE("build_parallel with medium dataset") {
    size_t num_rows = 10000;
    GlobalAllocator global(num_rows);
    Slabs slabs = create_slabs(global);
    column_t col = make_test_column(num_rows);
    collect_tuples_parallel(slabs, col, num_rows);
    CollectedTuples collected = merge_partitions(slabs);
    
    UnchainedHashtable ht;
    ht.build_parallel(collected);
    
    // Probe random keys
    std::vector<uint32_t> results;
    
    ht.probe(0, results);
    REQUIRE(results.size() == 1);
    REQUIRE(results[0] == 0);
    
    results.clear();
    ht.probe(5000, results);
    REQUIRE(results.size() == 1);
    REQUIRE(results[0] == 5000);
    
    results.clear();
    ht.probe(9999, results);
    REQUIRE(results.size() == 1);
    REQUIRE(results[0] == 9999);
    
    // Key not in table
    results.clear();
    ht.probe(99999, results);
    REQUIRE(results.empty());
}

TEST_CASE("build_parallel with large dataset") {
    size_t num_rows = 100000;
    GlobalAllocator global(num_rows);
    Slabs slabs = create_slabs(global);
    column_t col = make_test_column(num_rows);
    collect_tuples_parallel(slabs, col, num_rows);
    CollectedTuples collected = merge_partitions(slabs);
    
    UnchainedHashtable ht;
    ht.build_parallel(collected);
    
    // Probe a sample of keys (every 1000th)
    size_t found_count = 0;
    for (size_t i=0; i<num_rows; i+=1000) {
        std::vector<uint32_t> results;
        ht.probe(static_cast<int32_t>(i), results);
        if (results.size() == 1 && results[0] == static_cast<uint32_t>(i)) {
            found_count++;
        }
    }
    REQUIRE(found_count == 100);  // 10000/1000 = 100
}

TEST_CASE("build_parallel can rebuild") {
    size_t num_rows = 1000;
    GlobalAllocator global1(num_rows);
    Slabs slabs1 = create_slabs(global1);
    column_t col1 = make_test_column(num_rows);
    collect_tuples_parallel(slabs1, col1, num_rows);
    CollectedTuples collected1 = merge_partitions(slabs1);
    
    UnchainedHashtable ht;
    ht.build_parallel(collected1);
    
    std::vector<uint32_t> results;
    ht.probe(500, results);
    REQUIRE(results.size() == 1);
    REQUIRE(results[0] == 500);
    
    // Rebuild with different data
    GlobalAllocator global2(num_rows);
    Slabs slabs2 = create_slabs(global2);
    column_t col2;
    for (size_t i=0; i<num_rows; ++i) { // not using the helper to create different keys
        col2.push_back(value_t(static_cast<int32_t>(i + 10000)));
    }
    collect_tuples_parallel(slabs2, col2, num_rows);
    CollectedTuples collected2 = merge_partitions(slabs2);
    
    ht.build_parallel(collected2);
    
    // Old key should not exist
    results.clear();
    ht.probe(500, results);
    REQUIRE(results.empty());
    
    // New key should exist
    results.clear();
    ht.probe(10500, results);
    REQUIRE(results.size() == 1);
    REQUIRE(results[0] == 500);  // row_id is 500
}

TEST_CASE("build_parallel vs build produce same results") {
    size_t num_rows = 5000;
    
    // sequential build()
    UnchainedHashtable ht_seq;
    std::vector<HashTuple> tuples;
    for (size_t i=0; i<num_rows; ++i) {
        HashTuple t;
        t.key = static_cast<int32_t>(i);
        t.row_id = static_cast<uint32_t>(i);
        t.hash = 0;
        tuples.push_back(t);
    }
    ht_seq.build(tuples);
    
    // build_parallel()
    GlobalAllocator global(num_rows);
    Slabs slabs = create_slabs(global);
    column_t col = make_test_column(num_rows);
    collect_tuples_parallel(slabs, col, num_rows);
    CollectedTuples collected = merge_partitions(slabs);
    
    UnchainedHashtable ht_par;
    ht_par.build_parallel(collected);
    
    // Expect same results
    for (size_t i=0; i<num_rows; i+=100) {
        std::vector<uint32_t> results_seq, results_par;
        int32_t key = static_cast<int32_t>(i);
        
        ht_seq.probe(key, results_seq);
        ht_par.probe(key, results_par);
        
        REQUIRE(results_seq.size() == results_par.size());
        if (!results_seq.empty()) {
            REQUIRE(results_seq[0] == results_par[0]);
        }
    }
}

TEST_CASE("build_parallel with dup keys") {
    size_t num_rows = 1000;
    column_t col;

    // duplicates: keys 0-99 repeated 10 times each
    for(size_t rep=0; rep<10; ++rep) {
        for(size_t i=0; i<100; ++i) {
            col.push_back(value_t(static_cast<int32_t>(i)));
        }
    }

    GlobalAllocator global(num_rows);
    Slabs slabs = create_slabs(global);
    collect_tuples_parallel(slabs, col, num_rows);
    CollectedTuples collected = merge_partitions(slabs);

    UnchainedHashtable ht;
    ht.build_parallel(collected);

    // Probe for each key 0-99
    for (size_t i=0; i<100; ++i) {
        std::vector<uint32_t> results;
        ht.probe(static_cast<int32_t>(i), results);
        REQUIRE(results.size() == 10);
        std::sort(results.begin(), results.end()); // sort results to compare
        // Check that all row_ids are correct
        for (size_t j=0; j<10; ++j) {
            REQUIRE(results[j] == static_cast<uint32_t>(i+j*100)); // every 100 rows, same key
        }
    }
}

TEST_CASE("build_parallel with negative keys") {
    column_t col;
    for(int32_t i=-50; i<50; ++i) {
        col.push_back(value_t(i));
    }
    size_t num_rows = col.size();
    GlobalAllocator global(num_rows);
    Slabs slabs = create_slabs(global);
    collect_tuples_parallel(slabs, col, num_rows);
    CollectedTuples collected = merge_partitions(slabs);

    UnchainedHashtable ht;
    ht.build_parallel(collected);

    // Test negative key
    std::vector<uint32_t> results;
    ht.probe(-25, results);
    REQUIRE(results.size() == 1);
    REQUIRE(results[0] == 25);

    // Test the equal positive key
    results.clear();
    ht.probe(25, results);
    REQUIRE(results.size() == 1);
    REQUIRE(results[0] == 75); 
}