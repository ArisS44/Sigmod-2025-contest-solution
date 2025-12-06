#pragma once

#include "column_t.hpp"
#include "value_t.hpp"
#include "plan.h"
#include <tuple>
#include <vector>

ColumnarTable column_to_table(
    const std::vector<column_t>& columns,
    const std::vector<DataType>& column_types,
    const std::vector<ColumnarTable>& input_tables
);