// PageWriter.hpp

#pragma once

#include <vector>
#include <memory>
#include "value_t.hpp"
#include "plan.h"
#include "table.h"

// PageWriter Class
// Each page writer instance has the task of filling a page of a column in the ColumnarTable
// Page completion follows SIGMOD_README.md
// Page data is filled in vectors and when the page is full, the vectors are copied in the page buffer

class PageWriter {

    private:

        Page* page;     // 8192 byte page buffer
        DataType type;  // type of data inside page

        // Header fields(put in page when it is finalized)
        uint16_t n_r;  // number of rows
        uint16_t n_v;  // number of non-null values

        // Vectors that will be put in page when it's finalized
        std::vector<int32_t> int32_data;     // Data section of int32 page
        std::vector<char> char_data;         // Data section of VARCHAR page
        std::vector<uint16_t> offsets;       // Offsets' section of VARCHAR page
        std::vector<uint8_t> bitmap;         // Bitmap section

    public:

        // Constructor
        PageWriter(DataType t);

        // Checks if value fits in page
        bool can_fit(const value_t& value, uint16_t varchar_len) const;

        // Appends value or null to page / return the pages created by appending long string
        void append_null();
        void append_int32(int32_t x);
        void append_varchar(const char* data, uint16_t len);
        std::vector<Page*> append_long_page(const char* data, size_t len);

        // Finalizes page
        Page* end_page();

};