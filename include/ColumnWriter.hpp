// ColumnWriter.hpp

#pragma once

#include <vector>
#include <memory>
#include "value_t.hpp"
#include "plan.h"
#include "table.h"
#include "PageWriter.hpp"

// ColumnWriter Class
// Each column writer instance has the task of filling a column in the columnar table
// Inside it, it also creates PageWriters instances which fill pages of the column

class ColumnWriter {

    private:

        DataType type;                                  // Type of the data in the column
        std::vector<Page*> pages;                       // vector of pointers to the pages of the column
        std::unique_ptr<PageWriter> current_writer;     // current page writer

        void new_page();    // Creates new page
        
    public:

        // Constructor
        ColumnWriter(DataType type);

        /// Column creating functions ///

        void append(const value_t& value, const std::vector<ColumnarTable>& input_tables);  // appends value at column 

        Column end_column();    // finalizes column


};
