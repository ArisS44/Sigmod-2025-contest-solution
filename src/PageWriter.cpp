// PageWriter.cpp

#include "PageWriter.hpp"
#include <string>


// Helper function for setting bitmap
static inline void bitmap_set(std::vector<uint8_t>& bitmap, uint16_t row) {
    
    uint16_t byte_index = row / 8;      // index in bitmap
    if (byte_index >= bitmap.size()) {  // grow bitmap if needed
        bitmap.push_back(0);
    }
    uint8_t bit_index = row % 8;      // index of row in bit
    bitmap[byte_index] |= (uint8_t(1) << bit_index); // set bit


}


// Constructor
PageWriter::PageWriter(DataType t) : page(nullptr) , type(t) , n_r(0) , n_v(0) {
    bitmap.reserve(128); // reserve some capacity to avoid many reallocs
}

// Checks if value fits in page
bool PageWriter::can_fit(const value_t& value, uint16_t varchar_len) const {

    size_t current_bytes = 0;
    size_t bitmap_size = n_r/8 +1;
    current_bytes += (4 + bitmap_size);            // header and bitmap occurs in both INT32 and VARCHAR

    if (type == DataType::INT32) {      // int32
        current_bytes += (int32_data.size()*4);     // size of int32 data in page
        size_t future_bytes = current_bytes + (value.is_int32() ? 4 : 0);    // <- what size would be after appending
        return future_bytes <= PAGE_SIZE;
    }
    else if (varchar_len > PAGE_SIZE - 7) {  // long string never fits
        return false;
    }
    else {          // normal string
        current_bytes += (offsets.size()*2 + char_data.size());    // offset size + char data size
        size_t future_bytes = current_bytes + (value.is_varchar_ref() ? 2 + varchar_len : 0);  // 2(offset size) + varchar size or null
        return future_bytes <= PAGE_SIZE;
    }

}

// Appends value or null to page

void PageWriter::append_null(){
    
    if (n_r / 8 >= bitmap.size()) {    // Expand bitmap if needed
        bitmap.push_back(0);           // no bits set obviously
    }
 
    if (type == DataType::VARCHAR) { 
        offsets.push_back(static_cast<uint16_t>(char_data.size()));  // offset of null value in varchar page is offset of previous string
    }

    n_r++;
}

void PageWriter::append_int32(int32_t value) {
   
    // set bitmap, push value, update header values
    bitmap_set(bitmap, n_r);   
    int32_data.push_back(value);
    n_r++;
    n_v++;

}


void PageWriter::append_varchar(const char* data, uint16_t len) {

    // Set bitmap, push string, update offsets and header values
    bitmap_set(bitmap, n_r);
    char_data.insert(char_data.end(), data, data+len);   // vector consist of chars,  not strings
    offsets.push_back(static_cast<uint16_t>(char_data.size()));  // Add the offset after this string
    n_r++;
    n_v++;

}

std::vector<Page*> PageWriter::append_long_page(const char* data, size_t len) {

    size_t char_capacity = PAGE_SIZE - 4;

    std::vector<Page*> pages;
    pages.reserve(len / char_capacity + 1);    // reserve the pages needed 

    size_t offset = 0;
    bool first_page = true;

    while (offset < len) {

        // Allocate the special page
        Page* page = new Page();
        uint8_t* base = reinterpret_cast<uint8_t*>(page->data);

        // Construct header
        uint16_t page_type = first_page ? 0xffff : 0xfffe;  // n_r = page_type = 0xffff for first page and 0xfffe for continuation page
        // n_v = number of characters in page
        uint16_t chars_num = static_cast<uint16_t>((len - offset < char_capacity) ? len - offset : char_capacity) ; 

        first_page = false;

        // Copy header and string chunk to page
        memcpy(base, &page_type, sizeof(uint16_t));
        memcpy(base + 2, &chars_num, sizeof(uint16_t));
        memcpy(base + 4, data + offset, (size_t)chars_num);

        // update offset and pages
        offset += chars_num;
        pages.push_back(page);
    }

    return pages;

}

// Finalizes page (long string pages are handled in append_long_page and are finalized there)

Page* PageWriter::end_page() {
        
    if (n_r == 0)
        return nullptr;

    Page* page = new Page();
    uint8_t* base = reinterpret_cast<uint8_t*>(page->data);
    uint8_t* write = base + 4;

    // Copy header to page
    memcpy(base, &n_r, sizeof(uint16_t));
    memcpy(base + 2, &n_v, sizeof(uint16_t));

    // Copy int32 data to page
    if (type == DataType::INT32) {
        size_t bytes = int32_data.size() * 4;
        memcpy(write, int32_data.data(), bytes);
        write += bytes;
    }
    else {  // Copy varchar data to page
        size_t off_bytes = offsets.size() * 2;
        memcpy(write, offsets.data(), off_bytes);      // copy offsets
        write += off_bytes;
        memcpy(write, char_data.data(), char_data.size());  // copy string data
        write += char_data.size();
    }

    // Copy bitmap to end of page
    size_t bitmap_bytes = (n_r + 7) / 8;
    memcpy(base + PAGE_SIZE - bitmap_bytes, bitmap.data(), bitmap_bytes);

    return page;
}