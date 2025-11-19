// value_t.cpp

#include "value_t.hpp"
#include <iostream>
#include <ranges>
#include <vector>
#include <tuple>
#include <plan.h>  //For ColumnarTable.
#include <inner_column.h>

        // Bitmap utility function (from build_table.cpp)
inline bool get_bitmap(const uint8_t* bitmap, uint16_t idx) {
    auto byte_idx = idx / 8;
    auto bit      = idx % 8;
    return bitmap[byte_idx] & (1u << bit);
}

// Materialize VARCHAR values from references
std::string value_t::materialize(const ColumnarTable& table) const {

    // Check if this is a VARCHAR ref
    if (!is_varchar_ref()) {
        throw std::runtime_error("Cannot materialize non-VARCHAR value");
    }

    // Unpacking the 64-bit representation
    // This tell us where the string is located in columnar table
    uint32_t col_id  = get_col_id();
    uint32_t page_id = get_page_id();
    uint32_t offset  = get_offset();

    // Validate bounds to avoid crashes or wrong data access
    if (col_id >= table.columns.size()) {
        throw std::out_of_range("Column ID out of range during late materialization");
    }

    const auto& column = table.columns[col_id]; // Get the relevant column

    // Sanity check for VARCHAR column type
    if (column.type != DataType::VARCHAR) {
        throw std::runtime_error("Column type not VARCHAR during late materialization");
    }

    // Validate page index bounds
    if (page_id >= column.pages.size()) {
        throw std::runtime_error("Page index out of bounds during late materialization");
    }

    // Access page data (PAGE_SIZE is 8192 bytes)
    const std::byte* page_data = column.pages[page_id]->data;

    // Read first two bytes to determine string len
    uint16_t num_rows = *reinterpret_cast<const uint16_t*>(page_data);

    // -- Case 1: 0xffff Start of long string
    if (num_rows == 0xffff) {
        std::string result;
        
        // Read the number of characters in this first page (bytes 2-3)
        uint16_t num_chars = *reinterpret_cast<const uint16_t*>(page_data + 2);
        
        // String data starts at byte 4
        const char* str_data = reinterpret_cast<const char*>(page_data +4);
        
        // Copy the first chunk into the result string
        result.assign(str_data, num_chars);
        
        // Check for continuation pages (0xfffe)
        size_t next_page_id = page_id + 1;
        while (next_page_id < column.pages.size()) {
            const std::byte* continuation_page = column.pages[next_page_id]->data;
            uint16_t continuation_num_rows = *reinterpret_cast<const uint16_t*>(continuation_page);
            
            // If this page is a continuation (0xfffe), append its data
            if (continuation_num_rows == 0xfffe) {
                uint16_t continuation_chars = *reinterpret_cast<const uint16_t*>(continuation_page + 2);
                const char* continuation_data = reinterpret_cast<const char*>(continuation_page + 4);
                result.append(continuation_data, continuation_chars);
                next_page_id++;
            } else {
                // No more continuation pages, we're done
                break;
            }
        }
        
        return result;
    }
    // -- Case 2: Normal VARCHAR page

    // Read metadata (how many values are not null and offsets' begin)
    uint16_t num_not_null = *reinterpret_cast<const uint16_t*>(page_data +2);
    const uint16_t* offsets = reinterpret_cast<const uint16_t*>(page_data + 4);

    // String data starts after offsets array
    const char* string_data = reinterpret_cast<const char*>(page_data + 4 + num_not_null *2);

    // Take the bitmap at the end of the page for null checks
    const uint8_t* bitmap = reinterpret_cast<const uint8_t*>(page_data + PAGE_SIZE - (num_rows + 7) / 8);

    // Validate that offset is within page bounds (row_index > num_rows)
    if (offset >= num_rows) {
        throw std::out_of_range("Offset out of bounds during late materialization");
    }

    // Check if the value at the given offset is null
    // This should not happen if scans are correct (safety check)
    if (!get_bitmap(bitmap, offset)) {return "";} 

    // Find which not-null entry this offset corresponds to (only not-null ones count)
    uint16_t not_null_idx = 0;
    for (uint16_t i = 0; i < offset; ++i) {
        if (get_bitmap(bitmap, i)) {
            not_null_idx++;
        }
    }

    // Validate not-null index
    if (not_null_idx >= num_not_null) {
        throw std::out_of_range("Not-null index out of bounds during late materialization");
    }

    // Extract string using offsets
    uint16_t start_offset, end_offset;

    // Start is either 0 or the previous offset
    if (not_null_idx == 0) {start_offset = 0;}
    else {start_offset = offsets[not_null_idx - 1];}

    // End is always the current offset
    end_offset = offsets[not_null_idx];

    return std::string(string_data+start_offset, string_data + start_offset + end_offset);
    
}


std::vector<std::vector<value_t>> copy_scan(const ColumnarTable &table,
    const std::vector<std::tuple<size_t,DataType>>& output_attrs, size_t table_id){
        namespace views = std::ranges::views;
        
        std::vector<std::vector<value_t>> results(table.num_rows,std::vector<value_t>(output_attrs.size()));

        auto task = [&](size_t begin, size_t end){
            for(size_t column_idx = begin; column_idx < end ; ++column_idx){
                size_t in_col_idx = std::get<0>(output_attrs[column_idx]);
                auto& column = table.columns[in_col_idx];
                size_t row_idx = 0;
                size_t page_idx = 0;

                for(auto* page : column.pages | views::transform([](auto* page) {return page->data;})){
                    switch(column.type){
                        case DataType:: INT32:{
                            auto num_rows = *reinterpret_cast<uint16_t*>(page);
                            auto* data_begin = reinterpret_cast<int32_t*>(page + 4);
                            auto* bitmap = reinterpret_cast<uint8_t*>(page + PAGE_SIZE - (num_rows + 7) / 8);
                            uint16_t data_idx = 0;
                            for(uint16_t i = 0; i < num_rows ; ++i){
                                if(get_bitmap(bitmap, i)){
                                    auto value = data_begin[data_idx++];
                                    results[row_idx++][column_idx] = value_t::from_int32(value);
                                }else{
                                    results[row_idx++][column_idx] = value_t::from_null();
                                }
                            }
                            break;

                        }
                        case DataType::VARCHAR:{
                            auto num_rows = *reinterpret_cast<uint16_t*>(page);
                            if(num_rows == 0xffff){
                                value_t ref = value_t::from_varchar_ref(table_id,in_col_idx,page_idx,0);
                                results[row_idx++][column_idx] = ref;
                            }else if(num_rows == 0xfffe){

                            }else{
                                auto num_non_null = *reinterpret_cast<uint16_t*>(page + 2);
                                auto* offset_begin = reinterpret_cast<uint16_t*>(page + 4);
                                auto* bitmap = reinterpret_cast<uint8_t*>(page + PAGE_SIZE - (num_rows+7) / 8);
                                uint16_t data_idx = 0;
                                for(uint16_t i = 0; i<num_rows; ++i){
                                    if(get_bitmap(bitmap, i)){
                                        auto offset = offset_begin[data_idx++];

                                        value_t ref = value_t::from_varchar_ref(table_id, in_col_idx,page_idx, offset);
                                        results[row_idx++][column_idx] = ref;
                                    }else{
                                        results[row_idx++][column_idx] = value_t::from_null();
                                    }
                                }
                            }
                            break;

                        }
                        default: //Skip INT64/FP64

                            break;
                    }
                    page_idx++;
                }

            }
        };

        filter_tp.run(task, output_attrs.size());
        return results;
    }