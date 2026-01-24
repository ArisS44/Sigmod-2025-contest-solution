#include "catch2/catch_test_macros.hpp"
#include "../include/column_t.hpp"
#include "../include/value_t.hpp"
#include "../include/scan_late_mat.hpp"
#include "../include/plan.h"
#include <cstring>
#include <vector>

Page* create_non_null_int32_page(const std::vector<int32_t>& values){
    Page* page = new Page;
    memset(page->data, 0, PAGE_SIZE);

    uint8_t* data = reinterpret_cast<uint8_t*>(page->data);
    
    uint16_t num_rows = static_cast<uint16_t>(values.size());
    uint16_t num_not_null = num_rows;

    //write header: bytes 0-1 = num rows and bytes 2-3 = num_not_null
    memcpy(data, &num_rows, sizeof(uint16_t));
    memcpy(data + 2, &num_not_null, sizeof(uint16_t));

    //write data starting with offset 4
    int32_t* data_ptr = reinterpret_cast<int32_t*>(data + 4);
    for(size_t i = 0; i < values.size(); ++i){
        data_ptr[i] = values[i];
    }

    //bitmap an end, all bits set 
    uint8_t* bitmap = data + PAGE_SIZE - (num_rows + 7) / 8;
    for(size_t i = 0; i < values.size(); ++i){
        bitmap[i / 8] |= (1u << (i % 8));
    }
    return page;
}

Page* create_with_nulls_int32_page(const std::vector<int32_t>& values, const std::vector<bool>& is_null){
    Page* page = new Page;
    memset(page->data, 0, PAGE_SIZE);
    
    uint8_t* data = reinterpret_cast<uint8_t*>(page->data);
    
    uint16_t num_rows = static_cast<uint16_t>(values.size());
    uint16_t num_not_null = 0;
    for(bool n : is_null){
        if(!n) num_not_null++;
    }
    
    //header
    memcpy(data, &num_rows, sizeof(uint16_t));
    memcpy(data + 2, &num_not_null, sizeof(uint16_t));
    
    //write non-null data only
    int32_t* data_ptr = reinterpret_cast<int32_t*>(data + 4);
    size_t data_idx = 0;
    for(size_t i = 0; i < values.size(); ++i){
        if(!is_null[i]){
            data_ptr[data_idx++] = values[i];
        }
    }
    
    //write bitmap at end of page
    uint8_t* bitmap = data + PAGE_SIZE - (num_rows + 7) / 8;
    for(size_t i = 0; i < values.size(); ++i){
        if(!is_null[i]){
            bitmap[i / 8] |= (1u << (i % 8));
        }
    }
    
    return page;
}

Column create_test_column(DataType type, std::vector<Page*>& pages){
    Column col(type);
    for(Page* p : pages){
        col.pages.push_back(p);
    }
    return col;
}

TEST_CASE("int32_null_free : returns true for column with all non null values"){
    std::vector<Page*> pages;
    pages.push_back(create_non_null_int32_page({10,20,30,40,50}));

    Column col = create_test_column(DataType::INT32, pages);

    REQUIRE(int32_null_free(col) == true);
}

TEST_CASE("int32_null_free : returns false for column with nulls"){
    std::vector<Page*> pages;

    pages.push_back(create_with_nulls_int32_page({10,0,30,0,50}, {false, true, false, true, false}));

    Column col = create_test_column(DataType::INT32, pages);

    REQUIRE(int32_null_free(col) == false);
}

TEST_CASE("int32_null_free : returns false for VARCHAR columns"){
    Column col(DataType::VARCHAR);

    REQUIRE(int32_null_free(col) == false);
}

TEST_CASE("int32_null_free : multiple pages all non null"){
    std::vector<Page*> pages;

    pages.push_back(create_non_null_int32_page({1,2,3}));
    pages.push_back(create_non_null_int32_page({4,5,6}));
    pages.push_back(create_non_null_int32_page({7,8,9}));

    Column col = create_test_column(DataType::INT32, pages);

    REQUIRE(int32_null_free(col) == true);
}

TEST_CASE("int32_null_free : multiple pages, one has null"){
    std::vector<Page*> pages;

    pages.push_back(create_non_null_int32_page({1,2,3}));
    pages.push_back(create_with_nulls_int32_page({4,0,6}, {false, true, false}));
    pages.push_back(create_non_null_int32_page({7,8,9}));

    Column col = create_test_column(DataType::INT32, pages);

    REQUIRE(int32_null_free(col) == false);
}

//-----------column_t REFERENCED Mode------------

TEST_CASE("column_t REFERENCED: basic access"){
    std::vector<Page*> pages;
    pages.push_back(create_non_null_int32_page({10,20,30,40,50}));

    Column col = create_test_column(DataType::INT32, pages);

    //create column_t in referenced mode
    column_t ref_col(col, 5);

    REQUIRE(ref_col.size() == 5);
    REQUIRE(ref_col[0].is_int32());
    REQUIRE(ref_col[0].get_int32() == 10);
    REQUIRE(ref_col[1].get_int32() == 20);
    REQUIRE(ref_col[2].get_int32() == 30);
    REQUIRE(ref_col[3].get_int32() == 40);
    REQUIRE(ref_col[4].get_int32() == 50);
}

TEST_CASE("column_t REFERENCED: multiple pages"){
    std::vector<Page*> pages;

    pages.push_back(create_non_null_int32_page({10,20,30,40,50}));
    pages.push_back(create_non_null_int32_page({60,70,80,90,100}));

    Column col = create_test_column(DataType::INT32, pages);

    column_t ref_col(col, 10);

    REQUIRE(ref_col.size() == 10);

    //first page
    REQUIRE(ref_col[0].get_int32() == 10);
    REQUIRE(ref_col[4].get_int32() == 50);

    //second page
    REQUIRE(ref_col[5].get_int32() == 60);
    REQUIRE(ref_col[9].get_int32() == 100);
}

TEST_CASE("column_t REFERENCED : large page with many values"){
    std::vector<int32_t> values;
    for(int i = 0; i < 1000; ++i){
        values.push_back(i*10);
    }

    std::vector<Page*> pages;
    pages.push_back(create_non_null_int32_page(values));

    Column col = create_test_column(DataType::INT32, pages);

    column_t ref_col(col, 1000);

    REQUIRE(ref_col.size() == 1000);
    REQUIRE(ref_col[0].get_int32() == 0);
    REQUIRE(ref_col[500].get_int32() == 5000);
    REQUIRE(ref_col[999].get_int32() == 9990);
}

//this test verifies the optimization is working,
//because in REFERENCED mode we store pointers to original data, not copies
TEST_CASE("column_t REFERENCED: verify no data copy"){
    std::vector<Page*> pages;
    pages.push_back(create_non_null_int32_page({1,2,3}));

    Column col = create_test_column(DataType::INT32, pages);

    const int32_t* og_data = reinterpret_cast<const int32_t*>(reinterpret_cast<const uint8_t*>(pages[0]->data) + 4);

    column_t ref_col(col, 3);

    //access should return the same values
    REQUIRE(ref_col[0].get_int32() == og_data[0]);
    REQUIRE(ref_col[1].get_int32() == og_data[1]);
    REQUIRE(ref_col[2].get_int32() == og_data[2]);
}

TEST_CASE("column_t REFERENCED: empty column"){
    std::vector<Page*> pages;
    
    pages.push_back(create_non_null_int32_page({}));

    Column col = create_test_column(DataType::INT32, pages);
    column_t ref_col(col,0);

    REQUIRE(ref_col.size() == 0);
    REQUIRE(ref_col.empty());
}