// ColumnWriter.cpp

#include "ColumnWriter.hpp"
#include <string>

// Constructor
ColumnWriter::ColumnWriter(DataType t) : type(t) {
    newPage();  // first page of column
}


// Creates a new page of the column through PageWriter
void ColumnWriter::newPage() {
    current_writer = std::make_unique<PageWriter>(type);
}


// Appends a value to the column and modifies the page through PageWriter
void ColumnWriter::append(const value_t& value, const std::vector<ColumnarTable>& input_tables) {

    // if value_t is VARCHAR, materialize it
    uint16_t len = 0;
    std::string varchar;
    if (value.is_varchar_ref()) {
        uint32_t table_id = value.get_table_id();
        varchar = value.materialize(input_tables[table_id]);
        len = static_cast<uint16_t>(varchar.size());
    }

    // Check if the value fits the page
    // if not, finalize current page and create new one
    if (!current_writer->canFit(value,len)) {
        pages.push_back(current_writer->endPage());  // finalize current
        newPage();                                   // create new
    }

    // Append value based on type
    if (value.is_null()) {
        current_writer->appendNull();
    }
    else if (value.is_int32()) {
        current_writer->appendInt32(value.get_int32());
    }
    else { 
        current_writer->appendVarchar(varchar.data(), len);
    }

}


// finalizes last page and packs pages to a column for the ColumnarTable
Column ColumnWriter::endColumn() {

    // finalize last page
    pages.push_back(current_writer->endPage());

    // Iniatialize column with its data type and transfer all pages to its vector
    Column col;
    col.type = this->type;
    col.pages = std::move(this->pages);

    return col;
}