// Tests for Column_t (Task 2)
#include <catch2/catch_test_macros.hpp>
#include "../include/column_t.hpp"
#include "../include/value_t.hpp"
#include "../include/column_to_table.hpp"
#include "../include/plan.h"

//------------------------------- column_t unit tests ----------------------------

//-------------------------------CLASSIC TEST------------------------------

TEST_CASE("column_t default constructor is empty","[column_t]"){
    column_t col;
    REQUIRE(col.empty() == true);
    REQUIRE(col.size() == 0);
}

//------------------------------BASIC METHODS TESTS---------------------------

TEST_CASE("column_t push_back and size tracking","[column_t]"){
    column_t col;

    col.push_back(value_t(40));
    REQUIRE(col.size() == 1);
    REQUIRE(col[0].get_int32() == 40);

    col.push_back(value_t(41));
    col.push_back(value_t(42));
    REQUIRE(col.size() == 3);
    REQUIRE(col[1].get_int32() == 41);
    REQUIRE(col[2].get_int32() == 42);
}

TEST_CASE("column_t operator[] access","[column_t]"){
    column_t col;
    for(int i = 0; i < 10; ++i){
        col.push_back(value_t(i));
    }

    REQUIRE(col.size() == 10);
    REQUIRE(col[0].get_int32() == 0);
    REQUIRE(col[5].get_int32() == 5);
    REQUIRE(col[9].get_int32() == 9);
}

TEST_CASE("column_t: mulptiple pages","[column_t]"){
    column_t col;
    size_t vals_per_page = VAL_PER_PAGE;

    size_t total = vals_per_page * 2 + 100;

    for(int i = 0; i < total ;++i){
        col.push_back(value_t(static_cast<int32_t>(i)));
    }

    REQUIRE(col.size() == total);

    REQUIRE(col[0].get_int32() == 0);
    REQUIRE(col[vals_per_page - 1].get_int32() == static_cast<int32_t>(vals_per_page - 1));
    REQUIRE(col[vals_per_page].get_int32() == static_cast<int32_t>(vals_per_page));
    REQUIRE(col[total - 1].get_int32() == static_cast<int32_t>(total - 1));
}


TEST_CASE("Column_t reserve allocates pages","[column_t]"){
    column_t col;
    size_t cap = VAL_PER_PAGE * 3;

    col.reserve(cap);

    //should be able to add values without allocating new page
    for(size_t i = 0; i < cap; ++i){
        col.push_back(value_t(static_cast<int32_t>(i)));
    }

    REQUIRE(col.size() == cap);
    REQUIRE(col[cap - 1].get_int32() == static_cast<int32_t>(cap - 1));
}


TEST_CASE("column_t: move semantics", "[column_t]"){
    column_t col;

    for(int i = 0; i < 100; ++i){
        col.push_back(value_t(i));
    }

    column_t col_b(std::move(col));
    REQUIRE(col_b.size() == 100);
    REQUIRE(col_b[50].get_int32() == 50);

    column_t col_c(std::move(col_b));
    REQUIRE(col_c.size() == 100);
    REQUIRE(col_c[51].get_int32() == 51);

}


//------------------VALUE TYPE TESTS----------------------


TEST_CASE("column_t: VARCHAR refs", "[column_t]"){
    column_t col;

    col.push_back(value_t(1,2,0,10));
    col.push_back(value_t(2,3,5,20));

    REQUIRE(col.size() == 2);

    REQUIRE(col[0].is_varchar_ref() == true);
    REQUIRE(col[1].is_varchar_ref() == true);

    REQUIRE(col[0].get_table_id() == 1);
    REQUIRE(col[0].get_col_id() == 2);
    REQUIRE(col[0].get_page_id() == 0);
    REQUIRE(col[0].get_offset() == 10);

}

TEST_CASE("column_t: mixed value types", "[column_t]"){
    column_t col;
    
    col.push_back(value_t(42));
    col.push_back(value_t(1,1,0,5));
    col.push_back(value_t(100));
    
    REQUIRE(col.size() == 3);
    REQUIRE(col[0].is_int32() == true);
    REQUIRE(col[1].is_varchar_ref() == true);
    REQUIRE(col[2].is_int32() == true);
    
    REQUIRE(col[0].get_int32() == 42);
    REQUIRE(col[2].get_int32() == 100);
}

TEST_CASE("column_t: NULL values", "[column_t]"){
    column_t col;
    
    col.push_back(value_t());  
    col.push_back(value_t(42));
    col.push_back(value_t());
    
    REQUIRE(col.size() == 3);
    REQUIRE(col[0].is_null() == true);
    REQUIRE(col[1].is_null() == false);
    REQUIRE(col[1].is_int32() == true);
    REQUIRE(col[2].is_null() == true);
}

TEST_CASE("column_t: negative int32 values", "[column_t]"){
    column_t col;
    
    col.push_back(value_t(-100));
    col.push_back(value_t(-1));
    col.push_back(value_t(0));
    col.push_back(value_t(100));
    
    REQUIRE(col.size() == 4);
    REQUIRE(col[0].get_int32() == -100);
    REQUIRE(col[1].get_int32() == -1);
    REQUIRE(col[2].get_int32() == 0);
    REQUIRE(col[3].get_int32() == 100);
}



//-----------------LARGE SCALe,STRESS AND EDGE TESTS------------------------

TEST_CASE("column_t: large scale test", "[column_t][performance]"){
    column_t col;
    const size_t large_count = 100000;
    
    for (size_t i = 0; i < large_count; ++i){
        col.push_back(value_t(static_cast<int32_t>(i)));
    }
    
    REQUIRE(col.size() == large_count);
    REQUIRE(col[0].get_int32() == 0);
    REQUIRE(col[large_count / 2].get_int32() == static_cast<int32_t>(large_count / 2));
    REQUIRE(col[large_count - 1].get_int32() == static_cast<int32_t>(large_count - 1));
}

TEST_CASE("column_t: page boundary edge cases", "[column_t]"){
    column_t col;
    
    //fill exactly one page
    for (size_t i = 0; i < VAL_PER_PAGE; ++i){
        col.push_back(value_t(static_cast<int32_t>(i)));
    }
    REQUIRE(col.size() == VAL_PER_PAGE);
    
    //trigger new page
    col.push_back(value_t(999));
    REQUIRE(col.size() == VAL_PER_PAGE + 1);
    REQUIRE(col[VAL_PER_PAGE].get_int32() == 999);
}

TEST_CASE("column_t: exactly at page boundary", "[column_t]"){
    column_t col;
    
    for (size_t i = 0; i < VAL_PER_PAGE; ++i){
        col.push_back(value_t(static_cast<int32_t>(i)));
    }
    
    REQUIRE(col.size() == VAL_PER_PAGE);
    
    REQUIRE(col[VAL_PER_PAGE - 1].get_int32() == static_cast<int32_t>(VAL_PER_PAGE - 1));
}


//-------------------------COLUMN_TO_TABLE TESTS----------------------------


TEST_CASE("column_to_table: multiple INT32 columns", "[column_to_table]"){
    std::vector<column_t> cols(3);
    
    for (int i = 0; i < 5; ++i){
        cols[0].push_back(value_t(i));
        cols[1].push_back(value_t(i *10));
        cols[2].push_back(value_t(i * 100));
    }
    
    std::vector<DataType> types = {DataType::INT32,DataType::INT32,DataType::INT32};
    std::vector<ColumnarTable> input_tables;
    
    ColumnarTable result = column_to_table(cols, types, input_tables);
    
    REQUIRE(result.num_rows == 5);
    REQUIRE(result.columns.size() == 3);
    REQUIRE(result.columns[0].type == DataType::INT32);
    REQUIRE(result.columns[1].type == DataType::INT32);
    REQUIRE(result.columns[2].type == DataType::INT32);
}

TEST_CASE("column_t: stress test with multiple page allocations", "[column_t][stress]"){
    column_t col;
    const size_t num_pages = 10;
    const size_t total_values = VAL_PER_PAGE * num_pages;
    
    
    for (size_t i = 0; i < total_values; ++i) {
        col.push_back(value_t(static_cast<int32_t>(i)));
    }
    
    REQUIRE(col.size() == total_values);
    

    REQUIRE(col[0].get_int32() == 0);
    REQUIRE(col[VAL_PER_PAGE].get_int32() == static_cast<int32_t>(VAL_PER_PAGE));
    REQUIRE(col[total_values - 1].get_int32() == static_cast<int32_t>(total_values - 1));
    

    for (size_t page = 0; page < num_pages; ++page){
        size_t idx = page * VAL_PER_PAGE;
        REQUIRE(col[idx].get_int32() == static_cast<int32_t>(idx));
    }
}