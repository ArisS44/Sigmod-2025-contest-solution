// valuet_to_columnar.hpp

#pragma once

#include "value_t.hpp"
#include "plan.h"
#include <vector>
#include <tuple>


// Function that transforms row-based representation of output from vector<vector<value_t>>
// to ColumnarTable materializing the value_t string whenever needed from input_tables
ColumnarTable valuet_to_columnar(const std::vector<std::vector<value_t>>& rows,
                                 const std::vector<DataType>& column_types,
                                 const std::vector<ColumnarTable>& input_tables);
                                