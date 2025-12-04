#include "../include/column_to_table.hpp"
#include "ColumnWriter.hpp"


ColumnarTable column_to_table(
    const std::vector<column_t>& columns,
    const std::vector<DataType>& column_types,
    const std::vector<ColumnarTable>& input_tables
){

    ColumnarTable output;
    output.num_rows = columns.empty() ? 0 : columns[0].size();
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

    for(size_t col_idx = 0; col_idx< columns.size(); ++col_idx){
        const auto& column = columns[col_idx];
        for(size_t row_idx = 0; row_idx < column.size(); ++row_idx){
            column_writers[col_idx].append(column[row_idx], input_tables);
        }
    }

    for(size_t i =0; i < column_types.size(); i++){
        output.columns[i] = column_writers[i].end_column();
    }


    return output;
}