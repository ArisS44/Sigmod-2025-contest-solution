// value_t.cpp

#include "value_t.hpp"
#include <iostream>
#include <ranges>
#include <vector>
#include <tuple>
#include <plan.h>  //For ColumnarTable.
#include <inner_column.h>



/// Constructors ///

value_t::value_t() {
    data_bits = TAG_NULL;
}

value_t::value_t(int32_t value) {
    // first cast to uint32 to keep negatives(only needed for tests)
    data_bits = static_cast<uint64_t>(static_cast<uint32_t>(value)) | TAG_INT32;
}

value_t::value_t(uint32_t table_id, uint32_t col_id, uint32_t page_id, uint32_t offset) {
    data_bits = TAG_VARCHAR
            | ((uint64_t)offset   & OFFSET_MASK)
            | ((uint64_t)page_id  & PAGE_MASK)  << OFFSET_BITS
            | ((uint64_t)col_id   & COL_MASK)   << (OFFSET_BITS + PAGE_BITS)
            | ((uint64_t)table_id & TABLE_MASK) << (OFFSET_BITS + PAGE_BITS + COL_BITS);       
}

/// Type checks ///
bool value_t::is_int32() const {
    return (data_bits & MASK_TAG) == TAG_INT32;
}

bool value_t::is_varchar_ref() const {
    return (data_bits & MASK_TAG) == TAG_VARCHAR;
}

bool value_t::is_null() const {
    return (data_bits & MASK_TAG) == TAG_NULL;
}

/// Getters ///

int32_t value_t::get_int32() const {
    return static_cast<int32_t>(data_bits & ~MASK_TAG); // Clear the tag bits
}

uint32_t value_t::get_table_id() const {
    uint64_t packed = data_bits & ~MASK_TAG;
    return static_cast<uint32_t>((packed >> (OFFSET_BITS + PAGE_BITS + COL_BITS)) & TABLE_MASK);
}

uint32_t value_t::get_col_id() const {
    uint64_t packed = data_bits & ~MASK_TAG;
    return static_cast<uint32_t>((packed >> (OFFSET_BITS + PAGE_BITS)) & COL_MASK);
}

uint32_t value_t::get_page_id() const {
    uint64_t packed = data_bits & ~MASK_TAG;
    return static_cast<uint32_t>((packed >> OFFSET_BITS) & PAGE_MASK);
}

uint32_t value_t::get_offset() const {
    uint64_t packed = data_bits & ~MASK_TAG;
    return static_cast<uint32_t>(packed & OFFSET_MASK);
}

// Bitmap utility function (from build_table.cpp)
inline bool get_bitmap(const uint8_t* bitmap, uint16_t idx) {
    auto byte_idx = idx / 8;
    auto bit      = idx % 8;
    return bitmap[byte_idx] & (1u << bit);
}

// Materialize VARCHAR values from references
std::string value_t::materialize(const ColumnarTable& table) const {

    // Unpacking the 64-bit representation
    // This tell us where the string is located in columnar table
    uint32_t col_id  = get_col_id();
    uint32_t page_id = get_page_id();
    uint32_t offset  = get_offset();


    const auto& column = table.columns[col_id]; // Get the relevant column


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

    // Extract string using offsets
    uint16_t start_offset, end_offset;

    // Start is either 0 or the previous offset
    if (not_null_idx == 0) {start_offset = 0;}
    else {start_offset = offsets[not_null_idx - 1];}

    // End is always the current offset
    end_offset = offsets[not_null_idx];

    return std::string(string_data+start_offset, string_data + end_offset);
    
}