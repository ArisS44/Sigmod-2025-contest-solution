#include "catch2/catch_test_macros.hpp"
#include "../include/parallel_probing.hpp"
#include "../include/Unchained.hpp"
#include "../include/column_t.hpp"
#include "../include/value_t.hpp"
#include <set>
#include <algorithm>

using namespace Contest;

//---------HELPERS---------


UnchainedHashtable buiild_test_hashtable(const std::vector<int32_t>& keys){
    UnchainedHashtable ht;
    std::vector<HashTuple> tuples;
    for(size_t i = 0; i < keys.size(); ++i){
        tuples.push_back({0, keys[i], static_cast<uint32_t>(i)});
    }
    ht.build(tuples);
    return ht;
}

//create a column_t with int32 vals
column_t make_int_column(const std::vector<int32_t>& values){
    column_t col;
    for(int32_t v : values){
        col.push_back(value_t(v));
    }
    return col;
}

//extract int32 values from a column_t
std::vector<int32_t> extract(const column_t& col){
    std::vector<int32_t> result;
    for(size_t i = 0; i < col.size(); ++i){
        if(col[i].is_int32()){
            result.push_back(col[i].get_int32());
        }
    }
    return result;
}

//--------------thread results----------------

TEST_CASE("thread_results: init creates correct number of columns"){
    thread_results tr;

    SECTION("Single column"){
        tr.init(1);
        REQUIRE(tr.columns.size() == 1);
    }

    SECTION("Multiple columns"){
        tr.init(5);
        REQUIRE(tr.columns.size() == 5);
    }

    SECTION("Zero columns"){
        tr.init(0);
        REQUIRE(tr.columns.size() == 0);
    }
}

TEST_CASE("thread results : init columns are empty"){
    thread_results tr;
    tr.init(3);

    for(size_t i = 0; i < 3; ++i){
        REQUIRE(tr.columns[i].size() == 0);
    }
}

//---------------aggregate results--------------------

TEST_CASE("aggregate results merges empty thread results"){
    std::array<thread_results, THREADS_NUM> thread_res;

    for(auto& tr : thread_res){
        tr.init(2);
    }

    std::vector<column_t> final_output(2);
    aggregate_results(thread_res, final_output);

    REQUIRE(final_output[0].size() == 0);
    REQUIRE(final_output[1].size() == 0);
}

TEST_CASE("aggregate results merges single threaded results"){
    std::array<thread_results, THREADS_NUM> thread_res;
    for(auto& tr : thread_res){
        tr.init(2);
    }

    thread_res[0].columns[0].push_back(value_t(100));
    thread_res[0].columns[0].push_back(value_t(200));
    thread_res[0].columns[1].push_back(value_t(10));
    thread_res[0].columns[1].push_back(value_t(20));

    std::vector<column_t> final_output(2);
    aggregate_results(thread_res, final_output);

    REQUIRE(final_output[0].size() == 2);
    REQUIRE(final_output[1].size() == 2);

    auto col0 = extract(final_output[0]);
    auto col1 = extract(final_output[1]);

    REQUIRE(col0[0] == 100);
    REQUIRE(col0[1] == 200);
    REQUIRE(col1[0] == 10);
    REQUIRE(col1[1] == 20);
}

TEST_CASE("aggregate results merges multiple thread results in order"){
    std::array<thread_results, THREADS_NUM> thread_res;
    for(auto& tr : thread_res){
        tr.init(1);
    }

    for(size_t t = 0; t < THREADS_NUM; ++t){
        thread_res[t].columns[0].push_back(value_t(static_cast<int32_t>(t * 100)));
    }

    std::vector<column_t> final_output(1);
    aggregate_results(thread_res, final_output);

    REQUIRE(final_output[0].size() == THREADS_NUM);

    auto values = extract(final_output[0]);
    for(size_t i = 0; i < THREADS_NUM; ++i){
        REQUIRE(values[i] == static_cast<int32_t>(i * 100));
    }

}


//--------------parallel probe-----------

TEST_CASE("parallel probe with empty probe side"){
    //build side : [10,20,30]
    auto ht = buiild_test_hashtable({10,20,30});

    //empty probe col
    column_t probe_col;

    std::vector<column_t> left, right;
    left.push_back(make_int_column({10,20,30}));

    std::vector<std::tuple<size_t, DataType>> output_attrs = {{0, DataType::INT32}};
    std::vector<column_t> results(1);

    parallel_probe(ht, probe_col, 0, left, right, true, output_attrs, results);

    REQUIRE(results[0].size() == 0);

}

TEST_CASE("parallel probing with no matches"){
    auto ht = buiild_test_hashtable({10,20,30});

    column_t probe_col = make_int_column({100,200,300});

    std::vector<column_t> left, right;
    left.push_back(make_int_column({10,20,30}));
    right.push_back(make_int_column({100,200,300}));

    std::vector<std::tuple<size_t, DataType>> output_attrs = {{0, DataType::INT32}};
    std::vector<column_t> results(1);

    parallel_probe(ht, probe_col, probe_col.size(), left, right, true, output_attrs, results);

    REQUIRE(results[0].size() == 0);
}

TEST_CASE("parallel probiing with all matches"){
    auto ht = buiild_test_hashtable({10,20,30});

    column_t probe_col = make_int_column({10,20,30});

    std::vector<column_t> left, right;
    left.push_back(make_int_column({10,20,30}));
    right.push_back(make_int_column({10,20,30}));

    std::vector<std::tuple<size_t, DataType>> output_attrs = {
        {0, DataType::INT32},
        {1, DataType::INT32}
    };

    std::vector<column_t> results(2);

    parallel_probe(ht, probe_col, probe_col.size(), left, right, true, output_attrs, results);

    REQUIRE(results[0].size() == 3);
    REQUIRE(results[1].size() == 3);
}

TEST_CASE("parallel probing result count matches single threaded"){
    //build a larger dataset
    std::vector<int32_t> build_keys;
    for(int i = 0; i < 1000; ++i){
        build_keys.push_back(i);
    }

    auto ht = buiild_test_hashtable(build_keys);

    //probe with half the keys to get 500 matches 
    std::vector<int32_t> probe_keys;
    for(int i = 0; i < 1000; i+=2){
        probe_keys.push_back(i);
    }

    column_t probe_col = make_int_column(probe_keys);

    std::vector<column_t> left, right;
    left.push_back(make_int_column(build_keys));
    right.push_back(make_int_column(probe_keys));

    std::vector<std::tuple<size_t, DataType>> output_attrs = {{0,DataType::INT32}};
    std::vector<column_t> results(1);
    
    parallel_probe(ht, probe_col, probe_col.size(), left, right, true, output_attrs, results);
    
    REQUIRE(results[0].size() == 500);  //half the keys match
}

//--------------work stealing---------------

TEST_CASE("parallel probing processes all rows (work stealing correct)"){
    //creating enough
    size_t num_rows = PROBE_CHUNK_SIZE * THREADS_NUM * 2;

    std::vector<int32_t> keys;
    for(size_t i = 0; i < num_rows; ++i){
        keys.push_back(static_cast<int32_t>(i));
    }

    auto ht = buiild_test_hashtable(keys);
    column_t probe_col = make_int_column(keys);

    std::vector<column_t> left,right;
    left.push_back(make_int_column(keys));
    right.push_back(make_int_column(keys));

    std::vector<std::tuple<size_t, DataType>> output_attrs = {{0, DataType::INT32}};
    std::vector<column_t> results(1);

    parallel_probe(ht, probe_col, probe_col.size(), left, right, true, output_attrs, results);

    //every row should have exactly one match
    REQUIRE(results[0].size() == num_rows);
}

TEST_CASE("parallel probing handles uneven chunk distribution"){
    //number of rows that does not divide evenly by PROBE_CHUNK_SIZE
    size_t num_rows = PROBE_CHUNK_SIZE * 3 + 500; //3 full chunks and a partial
    
    std::vector<int32_t> keys;
    for(size_t i = 0; i < num_rows; ++i){
        keys.push_back(static_cast<int32_t>(i %100)); // some duplicates
    }

    auto ht = buiild_test_hashtable({});
    std::vector<HashTuple> build_tuples;
    for(int i = 0; i < 100; ++i){
        build_tuples.push_back({0, i, static_cast<uint32_t>(i)});
    }

    UnchainedHashtable ht2;
    ht2.build(build_tuples);

    column_t probe_col = make_int_column(keys);

    std::vector<column_t> left, right;
    std::vector<int32_t> left_keys;
    for(int i = 0; i < 100; ++i) left_keys.push_back(i);
    left.push_back(make_int_column(left_keys));
    right.push_back(make_int_column(keys));

    std::vector<std::tuple<size_t, DataType>> output_attrs = {{0, DataType::INT32}};
    std::vector<column_t> results(1);

    parallel_probe(ht2, probe_col, probe_col.size(), left, right, true, output_attrs, results);

    REQUIRE(results[0].size() == num_rows);
}

//------------duplicate keys-------------
TEST_CASE("parallel probing handles duplicate keys in build"){
    UnchainedHashtable ht;
    std::vector<HashTuple> tuples = {
        {0, 10, 0},
        {0, 10, 1},
        {0, 20, 2},
        {0, 20, 3},
        {0, 20, 4}
    };
    ht.build(tuples);

    //probe with [10, 20]
    column_t probe_col = make_int_column({10,20});

    std::vector<column_t> left, right;
    left.push_back(make_int_column({10,10,20,20,20}));
    right.push_back(make_int_column({10,20}));

    std::vector<std::tuple<size_t, DataType>> output_attrs = {{0, DataType::INT32}};

    std::vector<column_t> results(1);

    parallel_probe(ht, probe_col, probe_col.size(), left, right, true, output_attrs, results);

    //10 matches 2 rows, 20 matches 3 rows = 5 total
    REQUIRE(results[0].size() == 5);
}

TEST_CASE("parallel_probe build_left=true uses correct indices"){
    UnchainedHashtable ht;
    std::vector<HashTuple> tuples = {
        {0, 1, 0}, 
        {0, 2, 1}, 
        {0, 3, 2}
    };
    ht.build(tuples);
    
    //probe right side with key=2
    column_t probe_col = make_int_column({2});
    
    std::vector<column_t> left, right;
    left.push_back(make_int_column({100,200,300}));  //left values
    right.push_back(make_int_column({2})); // right values (probe keys)
    right.push_back(make_int_column({999})); // another right column
    
    std::vector<std::tuple<size_t, DataType>> output_attrs = {
        {0, DataType::INT32},  //from left
        {2, DataType::INT32}   //from right (index 2 = left.size() + 1)
    };
    std::vector<column_t> results(2);
    
    parallel_probe(ht, probe_col, probe_col.size(), left, right, true, output_attrs, results);
    
    REQUIRE(results[0].size() == 1);
    REQUIRE(results[1].size() == 1);
    
    //left value should be 200 (build_idx=1 for key=2)
    REQUIRE(extract(results[0])[0] == 200);

    //right value should be 999 (probe_idx=0)
    REQUIRE(extract(results[1])[0] == 999);
}


TEST_CASE("parallel_probe build_left=false uses correct indices"){
    UnchainedHashtable ht;
    std::vector<HashTuple> tuples = {
        {0, 1, 0},
        {0, 2, 1},
        {0, 3, 2}
    };
    ht.build(tuples);
    
    //probe left side with key=2
    column_t probe_col = make_int_column({2});
    
    std::vector<column_t> left, right;
    left.push_back(make_int_column({2})); //left values (probe keys)
    left.push_back(make_int_column({888})); //another left column
    right.push_back(make_int_column({100, 200, 300})); //right values
    
    std::vector<std::tuple<size_t, DataType>> output_attrs = {
        {1, DataType::INT32},  //from left (index 1)
        {2, DataType::INT32}   //from right (index 2 = left.size())
    };
    std::vector<column_t> results(2);
    
    parallel_probe(ht, probe_col, probe_col.size(), left, right, false, output_attrs, results);
       
    REQUIRE(results[0].size() == 1);
    REQUIRE(results[1].size() == 1);
    
    //left value should be 888 (probe_idx=0)
    REQUIRE(extract(results[0])[0] == 888);

    //right value should be 200 (build_idx=1 for key=2)
    REQUIRE(extract(results[1])[0] == 200);
}