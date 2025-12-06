// ColumnWriter.cpp
#include "ColumnWriter.hpp"
#include "PageWriter.hpp"
#include <string>

// Constructor
ColumnWriter::ColumnWriter(DataType t) : type(t) {
    new_page();  // first page of column
}


// Creates a new page of the column through PageWriter
void ColumnWriter::new_page() {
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
    if (!current_writer->can_fit(value,len)) {
        Page* current = current_writer->end_page();
        if (current != nullptr) {                     // finalize current
            pages.push_back(current);
        }
        new_page();                                   // create new
    }

    // Append value based on type
    if (value.is_null()) {
        current_writer->append_null();
    }
    else if (value.is_int32()) {
        current_writer->append_int32(value.get_int32());
    }
    else { 
        // long string page
        // we finalize 
        if (len > PAGE_SIZE - 7) {
            // get all pages needed for long string and append them in column's pages
            std::vector<Page*> long_pages = current_writer->append_long_page(varchar.data(), len);
            for (Page* long_page : long_pages) {
                pages.push_back(long_page);
            }
            // create new page
            new_page();
        }
        else {
            current_writer->append_varchar(varchar.data(), len);
        }     
    }

}


// finalizes last page and packs pages to a column for the ColumnarTable
Column ColumnWriter::end_column() {

    // finalize last page
    Page* last_page = current_writer->end_page();
    if(last_page != nullptr){
        pages.push_back(last_page);
    }
    //pages.push_back(current_writer->end_page());

    // Iniatialize column with its data type and transfer all pages to its vector
    Column col(type);
    col.pages = std::move(this->pages);

    return col;
}