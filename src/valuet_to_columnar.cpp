// valuet_to_columnar.cpp

#include "valuet_to_columnar.hpp"
#include "ColumnWriter.hpp"

// Function that transforms row-based representation of output from vector<vector<value_t>>
// to ColumnarTable materializing the value_t string whenever needed from input_tables
ColumnarTable valuet_to_columnar(const std::vector<std::vector<value_t>>& rows,
                                 const std::vector<DataType>& column_types,
                                 const std::vector<ColumnarTable>& input_tables) {
    
    // Initialize the ColumnarTable with the number of rows needed
    // and initialize its columns 
    ColumnarTable output;
    output.num_rows = rows.size();
    output.columns.reserve(column_types.size());
    for(DataType type : column_types) {
    output.columns.emplace_back(type);
}

    // Initialize column writers
    std::vector<ColumnWriter> column_writers;
    column_writers.reserve(column_types.size());
    for (DataType datatype : column_types ) {
        column_writers.emplace_back(datatype);
    }

    // Fill columns with data from the rows
    for (const auto& row : rows){
        for (size_t i = 0; i < column_types.size(); i++ ) {
            column_writers[i].append(row[i], input_tables);
        }
    }

    // Finalize columns and put them in output table
    for (size_t i = 0; i < column_types.size(); i++) {
        output.columns[i] = column_writers[i].end_column();
    }

    return output;

}