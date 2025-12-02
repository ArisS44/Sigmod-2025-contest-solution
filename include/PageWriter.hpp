// ColumnWriter.hpp

#pragma once

#include <vector>
#include <memory>
#include "value_t.hpp"
#include "plan.h"
#include "table.h"

// PageWriter Class
// Each page writer instance has the task of filling a page of a column in the ColumnarTable

class PageWriter {

    private:

        Page* page;     // 8192 byte page buffer
        DataType type;  // type of data inside page

        // Header fields(put in page when it is finalized)
        uint16_t n_r;  // number of rows
        uint16_t n_v;  // number of non-null values

        /// Pointers needed for building the page ///
        // to kanw aurio





    public:

        // Constructor
        PageWriter(DataType t);

        // Checks if value fits in page
        bool canFit(const value_t& value, uint16_t varchar_len) const;

        // Appends value or null to page
        void appendNull();
        void appendInt32(int32_t x);
        void appendVarchar(const char* data, uint16_t len);


        // Finalizes page
        Page* endPage();

};