// scan_late_mat.hpp

#pragma once

#include "column_t.hpp"
#include <vector>
#include <tuple>
#include "value_t.hpp"
#include "plan.h"

// Late materialization scan

// Produces vector<vector<value_t>> from ColumnarTable
std::vector<column_t> copy_scan_lm(
    const ColumnarTable &table,
    const std::vector<std::tuple<size_t,DataType>>& output_attrs,
    size_t table_id
);

bool int32_null_free(const Column &column);