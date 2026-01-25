// Tests for tuple_collector
#include <catch2/catch_test_macros.hpp>
#include "../include/tuple_collector.hpp"

using namespace Contest;

// Helper to create a column_t with test data
column_t make_test_column(size_t num_rows) {
    column_t col;
    for (size_t i = 0; i < num_rows; ++i) {
        col.push_back(value_t(static_cast<int32_t>(i)));
    }
    return col;
}

TEST_CASE("create_slabs creates correct number of slabs") {
    GlobalAllocator global(1000);
    Slabs slabs = create_slabs(global);
    
    REQUIRE(slabs.size() == THREADS_NUM);
    for (size_t i = 0; i < THREADS_NUM; ++i) {
        REQUIRE(slabs[i] != nullptr);
    }
}

TEST_CASE("collect_tuples_parallel with empty input") {
    GlobalAllocator global(0);
    Slabs slabs = create_slabs(global);
    column_t empty_col;
    
    collect_tuples_parallel(slabs, empty_col, 0);
    
    // No tuples collected
    for (size_t t = 0; t < THREADS_NUM; ++t) {
        for (size_t p = 0; p < PARTITION_NUM; ++p) {
            REQUIRE(slabs[t]->get_count(p) == 0);
        }
    }
}

TEST_CASE("collect_tuples_parallel collects all tuples") {
    size_t num_rows = 10000;
    GlobalAllocator global(num_rows);
    Slabs slabs = create_slabs(global);
    column_t col = make_test_column(num_rows);
    
    collect_tuples_parallel(slabs, col, num_rows);
    
    // Count total tuples across all slabs and partitions
    size_t total = 0;
    for (size_t t = 0; t < THREADS_NUM; ++t) {
        for (size_t p = 0; p < PARTITION_NUM; ++p) {
            total += slabs[t]->get_count(p);
        }
    }
    REQUIRE(total == num_rows);
}

TEST_CASE("merge_partitions produces correct total count") {
    size_t num_rows = 10000;
    GlobalAllocator global(num_rows);
    Slabs slabs = create_slabs(global);
    column_t col = make_test_column(num_rows);
    
    collect_tuples_parallel(slabs, col, num_rows);
    CollectedTuples result = merge_partitions(slabs);
    
    REQUIRE(result.total_tuples == num_rows);
    
    // Also verify sum of partition counts
    size_t sum = 0;
    for (size_t p = 0; p < PARTITION_NUM; ++p) {
        sum += result.partitions[p].tuple_count;
    }
    REQUIRE(sum == num_rows);
}

TEST_CASE("tuples have correct row_id after collection") {
    size_t num_rows = 100;
    GlobalAllocator global(num_rows);
    Slabs slabs = create_slabs(global);
    column_t col = make_test_column(num_rows);
    
    collect_tuples_parallel(slabs, col, num_rows);
    CollectedTuples result = merge_partitions(slabs);
    
    std::vector<bool> seen(num_rows, false);
    for (size_t p = 0; p < PARTITION_NUM; ++p) {
        result.partitions[p].for_each_tuple([&seen](const HashTuple& t) {
            seen[t.row_id] = true;
        });
    }
    
    // All row_ids should have been seen
    for (size_t i = 0; i < num_rows; ++i) {
        REQUIRE(seen[i] == true);
    }
}

TEST_CASE("tuples have correct key after collection") {
    size_t num_rows = 100;
    GlobalAllocator global(num_rows);
    Slabs slabs = create_slabs(global);
    column_t col = make_test_column(num_rows);
    
    collect_tuples_parallel(slabs, col, num_rows);
    CollectedTuples result = merge_partitions(slabs);
    
    for (size_t p = 0; p < PARTITION_NUM; ++p) {
        result.partitions[p].for_each_tuple([](const HashTuple& t) {
            REQUIRE(t.key == static_cast<int32_t>(t.row_id));
        });
    }
}

TEST_CASE("hash is computed for each tuple") {
    size_t num_rows = 100;
    GlobalAllocator global(num_rows);
    Slabs slabs = create_slabs(global);
    column_t col = make_test_column(num_rows);
    
    collect_tuples_parallel(slabs, col, num_rows);
    CollectedTuples result = merge_partitions(slabs);
    
    for (size_t p = 0; p < PARTITION_NUM; ++p) {
        result.partitions[p].for_each_tuple([](const HashTuple& t) {
            uint64_t expected = UnchainedHashtable::hash32(t.key);
            REQUIRE(t.hash == expected);
        });
    }
}

//  edge case tests

TEST_CASE("tuples partition correctly by hash prefix") {
    size_t num_rows = 5000;
    GlobalAllocator global(num_rows);
    Slabs slabs = create_slabs(global);
    column_t col = make_test_column(num_rows);
    
    collect_tuples_parallel(slabs, col, num_rows);
    CollectedTuples result = merge_partitions(slabs);
    
    for (size_t p = 0; p < PARTITION_NUM; ++p) {
        result.partitions[p].for_each_tuple([p](const HashTuple& t) {
            uint64_t expected_partition = t.hash >> (64 - PARTITION_BITS);
            REQUIRE(expected_partition == p);
        });
    }
}

TEST_CASE("collect_tuples_parallel with negative keys") {
    size_t num_rows = 1000;
    GlobalAllocator global(num_rows);
    Slabs slabs = create_slabs(global);
    column_t col;
    
    for (size_t i = 0; i < num_rows; ++i) {
        col.push_back(value_t(static_cast<int32_t>(i) - 500));
    }
    
    collect_tuples_parallel(slabs, col, num_rows);
    CollectedTuples result = merge_partitions(slabs);
    
    REQUIRE(result.total_tuples == num_rows);
    
    std::vector<bool> seen(num_rows, false);
    for (size_t p = 0; p < PARTITION_NUM; ++p) {
        result.partitions[p].for_each_tuple([&seen, num_rows](const HashTuple& t) {
            int32_t expected_key = static_cast<int32_t>(t.row_id) - 500;
            REQUIRE(t.key == expected_key);
            seen[t.row_id] = true;
        });
    }
    for (size_t i = 0; i < num_rows; ++i) {
        REQUIRE(seen[i] == true);
    }
}
