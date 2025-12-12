// Tests for Late Materialization (Task 1)
#include <catch2/catch_test_macros.hpp>
#include "value_t.hpp"
#include "valuet_to_columnar.hpp"
#include "PageWriter.hpp"
#include "ColumnWriter.hpp"
#include <plan.h>
#include <table.h>
#include <cstdint>
#include <string>
#include <vector>

// Value_t basics
TEST_CASE("value_t types") {
    
    
    value_t null_val;
    REQUIRE(null_val.is_null());
    
    value_t int_val(67);
    REQUIRE(int_val.is_int32());
    REQUIRE(int_val.get_int32() == 67);
    
    value_t ref(5, 3, 100, 50);
    REQUIRE(ref.is_varchar_ref());
    REQUIRE(ref.get_table_id() == 5);
    REQUIRE(ref.get_col_id() == 3);
    REQUIRE(ref.get_page_id() == 100);
    REQUIRE(ref.get_offset() == 50);

    value_t vmin(INT32_MIN);
    REQUIRE(vmin.get_int32() == INT32_MIN);

    value_t vmax(INT32_MAX);
    REQUIRE(vmax.get_int32() == INT32_MAX);

    value_t neg(-67);
    REQUIRE(neg.is_int32());
    REQUIRE(neg.get_int32() == -67);

    REQUIRE(sizeof(value_t) == 8);
}


// Create a VARCHAR page from strings(Helper)
Page* create_varchar_page(const std::vector<std::string>& strings) {
    
    Page* page = new Page();
    uint8_t* base = reinterpret_cast<uint8_t*>(page->data);
    
    // n_r and n_v
    uint16_t n_r = strings.size();
    uint16_t n_v = strings.size();  
    memcpy(base, &n_r, sizeof(uint16_t));
    memcpy(base + 2, &n_v, sizeof(uint16_t));
    
    // offsets, string data and bitmap
    uint16_t* offsets = reinterpret_cast<uint16_t*>(base + 4);
    char* str_data = reinterpret_cast<char*>(base + 4 + n_r * 2);
    uint8_t* bitmap = base + PAGE_SIZE - (n_r + 7) / 8;
    memset(bitmap, 0xFF, (n_r + 7) / 8);
    
    // Write strings and offsets
    size_t offset = 0;
    for (size_t i = 0; i < strings.size(); i++) {
        memcpy(str_data + offset, strings[i].data(), strings[i].size());
        offset += strings[i].size();
        offsets[i] = offset;
    }
    
    return page;
}

// Materialization (base case, normal page)
TEST_CASE("materialize simple strings") {

    ColumnarTable table;
    table.num_rows = 3;
    table.columns.emplace_back(DataType::VARCHAR);
    
    std::vector<std::string> strings = {"hello", "world", "test"};
    table.columns[0].pages.push_back(create_varchar_page(strings));
    
    
    value_t ref0(0, 0, 0, 0);  
    value_t ref1(0, 0, 0, 1);  
    value_t ref2(0, 0, 0, 2);  
    
    REQUIRE(ref0.materialize(table) == "hello");
    REQUIRE(ref1.materialize(table) == "world");
    REQUIRE(ref2.materialize(table) == "test");
}

TEST_CASE("materialize empty string") {
    ColumnarTable table;
    table.num_rows = 2;
    table.columns.emplace_back(DataType::VARCHAR);
    
    std::vector<std::string> strings = {"", "data"};
    table.columns[0].pages.push_back(create_varchar_page(strings));
    
    value_t ref0(0, 0, 0, 0);
    value_t ref1(0, 0, 0, 1);
    
    REQUIRE(ref0.materialize(table) == "");
    REQUIRE(ref1.materialize(table) == "data");
}

// Create a long string page (Helper)
Page* create_long_string_page(const char* data, size_t len, bool is_first_page = true) {
    Page* page = new Page();
    uint8_t* base = reinterpret_cast<uint8_t*>(page->data);
    
    uint16_t marker = is_first_page ? 0xffff : 0xfffe;
    memcpy(base, &marker, sizeof(uint16_t));
    size_t chars_in_page = std::min(len, PAGE_SIZE - 4);
    uint16_t n_chars = static_cast<uint16_t>(chars_in_page);
    memcpy(base + 2, &n_chars, sizeof(uint16_t));
    memcpy(base + 4, data, chars_in_page);
    
    return page;
}

// Materialization (special case, long strings)
TEST_CASE("materialize long string - single page", "[materialize][long]") {
    
    std::string long_str(PAGE_SIZE - 4, 'x');
    
    ColumnarTable table;
    table.num_rows = 1;
    table.columns.emplace_back(DataType::VARCHAR);
    
    table.columns[0].pages.push_back(
        create_long_string_page(long_str.data(), long_str.size(), true)
    );
    
    value_t ref(0, 0, 0, 0);
    std::string result = ref.materialize(table);
    
    REQUIRE(result.size() == long_str.size());
    REQUIRE(result == long_str);

}

TEST_CASE("materialize long string - multiple pages", "[materialize][long]") {

    size_t chunk_size = PAGE_SIZE - 4;
    std::string first_chunk(chunk_size, 'a');
    std::string second_chunk(1000, 'b');
    std::string expected = first_chunk + second_chunk;
    
    ColumnarTable table;
    table.num_rows = 1;
    table.columns.emplace_back(DataType::VARCHAR);
    

    table.columns[0].pages.push_back(
        create_long_string_page(first_chunk.data(), first_chunk.size(), true)
    );
    

    table.columns[0].pages.push_back(
        create_long_string_page(second_chunk.data(), second_chunk.size(), false)
    );
    
    value_t ref(0, 0, 0, 0);
    std::string result = ref.materialize(table);
    
    REQUIRE(result.size() == expected.size());
    REQUIRE(result == expected);

}

// Page writer tests

TEST_CASE("PageWriter - INT32 page") {
    
    PageWriter writer(DataType::INT32);
    writer.append_int32(42);
    writer.append_int32(-100);
    writer.append_null();
    writer.append_int32(999);
    Page* page = writer.end_page();

    uint8_t* data = reinterpret_cast<uint8_t*>(page->data);
    
    uint16_t n_r, n_v;
    memcpy(&n_r, data, sizeof(uint16_t));
    memcpy(&n_v, data + 2, sizeof(uint16_t));
    REQUIRE(n_r == 4);
    REQUIRE(n_v == 3);
    
    int32_t* values = reinterpret_cast<int32_t*>(data + 4);
    REQUIRE(values[0] == 42);
    REQUIRE(values[1] == -100);
    REQUIRE(values[2] == 999);
    
    uint8_t* bitmap = data + PAGE_SIZE - 1;
    REQUIRE((bitmap[0] & 0b0001) != 0);
    REQUIRE((bitmap[0] & 0b0010) != 0);
    REQUIRE((bitmap[0] & 0b0100) == 0);
    REQUIRE((bitmap[0] & 0b1000) != 0);
    
    delete page;
}

TEST_CASE("PageWriter - VARCHAR page") {
    
    PageWriter writer(DataType::VARCHAR);
    writer.append_varchar("hello", 5);
    writer.append_varchar("world", 5);
    writer.append_null();
    writer.append_varchar("!", 1);
    
    Page* page = writer.end_page();
    uint8_t* data = reinterpret_cast<uint8_t*>(page->data);
    
    uint16_t n_r, n_v;
    memcpy(&n_r, data, sizeof(uint16_t));
    memcpy(&n_v, data + 2, sizeof(uint16_t));
    REQUIRE(n_r == 4);
    REQUIRE(n_v == 3);
    
    uint16_t* offsets = reinterpret_cast<uint16_t*>(data + 4);
    REQUIRE(offsets[0] == 5);
    REQUIRE(offsets[1] == 10);
    REQUIRE(offsets[2] == 10);
    REQUIRE(offsets[3] == 11);
    
    char* str_data = reinterpret_cast<char*>(data + 4 + n_r * 2);
    REQUIRE(strncmp(str_data, "helloworld!", 11) == 0);
    
    delete page;
}

TEST_CASE("PageWriter - long string") {
    
    PageWriter writer(DataType::VARCHAR);
    std::string long_str(PAGE_SIZE, 'x');
    std::vector<Page*> pages = writer.append_long_page(long_str.data(), long_str.size());
    
    REQUIRE(pages.size() == 2);
    
    uint16_t marker1, marker2;
    memcpy(&marker1, pages[0]->data, sizeof(uint16_t));
    memcpy(&marker2, pages[1]->data, sizeof(uint16_t));
    REQUIRE(marker1 == 0xffff);
    REQUIRE(marker2 == 0xfffe);
    
    for (auto* page : pages) delete page;
}

// Column Writer tests
TEST_CASE("ColumnWriter - INT32 column") {
    
    std::vector<ColumnarTable> input_tables;

    ColumnWriter writer(DataType::INT32);
    writer.append(value_t(100), input_tables);
    writer.append(value_t(200), input_tables);
    writer.append(value_t(), input_tables);
    writer.append(value_t(300), input_tables);
    Column col = writer.end_column();
    
    REQUIRE(col.type == DataType::INT32);
    REQUIRE(col.pages.size() == 1);
    
    uint8_t* data = reinterpret_cast<uint8_t*>(col.pages[0]->data);

    uint16_t n_r;
    memcpy(&n_r, data, sizeof(uint16_t));
    REQUIRE(n_r == 4);
}

TEST_CASE("ColumnWriter - VARCHAR column") {
    
    ColumnarTable input_table;
    input_table.num_rows = 4;
    input_table.columns.emplace_back(DataType::VARCHAR);
    std::vector<std::string> strings = {"hello", "world", "foo", "bar"};
    input_table.columns[0].pages.push_back(create_varchar_page(strings));
    std::vector<ColumnarTable> input_tables;
    input_tables.push_back(std::move(input_table));
    
    ColumnWriter writer(DataType::VARCHAR);
    writer.append(value_t(0, 0, 0, 0), input_tables);
    writer.append(value_t(0, 0, 0, 1), input_tables);
    writer.append(value_t(), input_tables);
    writer.append(value_t(0, 0, 0, 3), input_tables);
    Column col = writer.end_column();
    
    REQUIRE(col.type == DataType::VARCHAR);
    REQUIRE(col.pages.size() == 1);
    
    uint8_t* data = reinterpret_cast<uint8_t*>(col.pages[0]->data);
    
    uint16_t n_r, n_v;
    memcpy(&n_r, data, sizeof(uint16_t));
    memcpy(&n_v, data + 2, sizeof(uint16_t));
    REQUIRE(n_r == 4);
    REQUIRE(n_v == 3);
    
    uint16_t* offsets = reinterpret_cast<uint16_t*>(data + 4);
    REQUIRE(offsets[0] == 5);
    REQUIRE(offsets[1] == 10);
    REQUIRE(offsets[2] == 10);
    REQUIRE(offsets[3] == 13);
    
    char* str_data = reinterpret_cast<char*>(data + 4 + n_r * 2);
    REQUIRE(strncmp(str_data, "helloworldbar", 13) == 0);
}

TEST_CASE("valuet_to_columnar") {
    std::vector<std::vector<value_t>> rows = {
        {value_t(1), value_t()},
        {value_t(), value_t(4)},
        {value_t(5), value_t(6)}
    };
    
    std::vector<DataType> types = {DataType::INT32, DataType::INT32};
    std::vector<ColumnarTable> input_tables;
    
    ColumnarTable result = valuet_to_columnar(rows, types, input_tables);
    
    REQUIRE(result.num_rows == 3);
    REQUIRE(result.columns.size() == 2);
    REQUIRE(result.columns[0].type == DataType::INT32);
    REQUIRE(result.columns[1].type == DataType::INT32);
}