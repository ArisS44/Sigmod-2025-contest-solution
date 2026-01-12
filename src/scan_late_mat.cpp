// scan_late_mat.cpp
#include "column_t.hpp"
#include "scan_late_mat.hpp"
#include <ranges>
#include <inner_column.h>
#include <range/v3/all.hpp>

// Bitmap utility function (from build_table.cpp)
inline bool get_bitmap(const uint8_t* bitmap, uint16_t idx) {
    auto byte_idx = idx / 8;
    auto bit      = idx % 8;
    return bitmap[byte_idx] & (1u << bit);
}

//Utility function to find if a int32 page is null free
bool int32_null_free(const Column &column){
    if(column.type != DataType::INT32) return false;

    for(auto *ptr : column.pages){
        const uint8_t *page = reinterpret_cast<const uint8_t*>(ptr->data);
        uint16_t num_rows = *reinterpret_cast<const uint16_t*>(page);
        uint16_t num_not_null = *reinterpret_cast<const uint16_t*>(page + 2);

        if(num_rows != num_not_null){
            return false;
        }
    }

    return true;
}

std::vector<column_t> copy_scan_lm(const ColumnarTable &table,
    const std::vector<std::tuple<size_t,DataType>>& output_attrs, size_t table_id){
        namespace views = ranges::views;
        
        // Type changed to value_t
        std::vector<column_t> results(output_attrs.size());

        auto task = [&](size_t begin, size_t end){
            for(size_t column_idx = begin; column_idx < end ; ++column_idx){
                size_t in_col_idx = std::get<0>(output_attrs[column_idx]);
                auto& column = table.columns[in_col_idx];
                size_t row_idx = 0; // Tracks current row in results
                size_t page_idx = 0; // Tracks page idx for refs

                for(auto* page : column.pages | views::transform([](auto* page) {return page->data;})){
                    switch(column.type){
                        case DataType:: INT32:{
                            //check to see if we can directly pass the column
                            if(int32_null_free(column)){
                                //zero copy, referencing original pages directly
                                results[column_idx] = column_t(column, table.num_rows);
                            }else{

                                // Direct copy for INT32
                                auto num_rows = *reinterpret_cast<uint16_t*>(page);
                                auto* data_begin = reinterpret_cast<int32_t*>(page + 4);
                                auto* bitmap = reinterpret_cast<uint8_t*>(page + PAGE_SIZE - (num_rows + 7) / 8);
                                uint16_t data_idx = 0;
                                for(uint16_t i = 0; i < num_rows ; ++i){
                                    if(get_bitmap(bitmap, i)){
                                        auto value = data_begin[data_idx++]; 
                                        results[column_idx].push_back(value_t(value));
                                    }else{
                                        results[column_idx].push_back(value_t());
                                    }
                                }
                                break;
                            }

                        }
                        case DataType::VARCHAR:{
                            auto num_rows = *reinterpret_cast<uint16_t*>(page);
                            if(num_rows == 0xffff){
                                // Long string start, create ref
                                // offset is 0 since whole page is one string
                                value_t ref = value_t(table_id,in_col_idx,page_idx,0);
                                results[column_idx].push_back(ref);
                            }else if(num_rows == 0xfffe){
                                // Skip continuation page - no new rows, handled in materialize()
                            }else{
                                // Normal VARCHAR page, ref creation for each not null row
                                auto num_non_null = *reinterpret_cast<uint16_t*>(page + 2);
                                auto* offset_begin = reinterpret_cast<uint16_t*>(page + 4);
                                auto* bitmap = reinterpret_cast<uint8_t*>(page + PAGE_SIZE - (num_rows+7) / 8);
                                uint16_t data_idx = 0;
                                for(uint16_t i = 0; i<num_rows; ++i){
                                    if(get_bitmap(bitmap, i)){

                                        // Store 64-bit pack instead of full string
                                        value_t ref = value_t(table_id, in_col_idx,page_idx, i);
                                        results[column_idx].push_back(ref);
                                    }else{
                                        results[column_idx].push_back(value_t());
                                    }
                                }
                            }
                            break;

                        }
                        default: // Skip INT64/FP64

                            break;
                    }
                    page_idx++;
                }

            }
        };

        filter_tp.run(task, output_attrs.size());
        return results;
    }