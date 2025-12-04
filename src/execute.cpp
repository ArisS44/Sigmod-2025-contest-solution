#include <hardware.h>
#include <plan.h>
#include <table.h>
#include <chrono>
#include <iostream>
#include <iomanip>
#include "column_t.hpp"
#include "value_t.hpp"
#include "scan_late_mat.hpp"
#include "valuet_to_columnar.hpp"
#include "column_to_table.hpp"
#include <range/v3/all.hpp>

// Include the appropriate hash table implementation based on compile-time flags

#include <RobinHoodHash.hpp>

namespace Contest {

using ExecuteResult = std::vector<column_t>;//now is value_t as instructed

ExecuteResult execute_impl(const Plan& plan, size_t node_idx);

// Per-query accumulators for profiling (reset per query)
thread_local long long total_insert_time_ns = 0;
thread_local long long total_lookup_time_ns = 0;

// Global accumulators across all queries (never reset)
static long long global_insert_time_ns = 0;
static long long global_lookup_time_ns = 0;
static int query_count = 0;

struct JoinAlgorithm {
    bool                                             build_left;
    ExecuteResult&                                   left;
    ExecuteResult&                                   right;
    ExecuteResult&                                   results;
    size_t                                           left_col, right_col;
    const std::vector<std::tuple<size_t, DataType>>& output_attrs;


    
    template <class T>
    auto run() {
        namespace views = ranges::views;

        size_t left_rows = left.empty() ? 0 : left[0].size();
        size_t right_rows = right.empty() ? 0 : right[0].size();
        
        // Initialize hash table with size based on build side
        size_t build_size = build_left ? left_rows : right_rows;
        
        //building on int32, since we either have: INT32 or VARCHAR refs.
        RobinHood<int32_t> hash_table(build_size);
        auto insert_start = std::chrono::high_resolution_clock::now();
        if (build_left) {

            const column_t& left_key_col = left[left_col];
            for(size_t row_idx = 0; row_idx < left_rows; ++row_idx){
                value_t key_value = left_key_col[row_idx];
                if(key_value.is_int32()){
                    int32_t key = key_value.get_int32();
                    hash_table.insert(key,row_idx);
                }

            }    
            
            auto insert_end = std::chrono::high_resolution_clock::now();
            total_insert_time_ns += std::chrono::duration_cast<std::chrono::nanoseconds>(insert_end - insert_start).count();
            auto lookup_start = std::chrono::high_resolution_clock::now();

            const column_t& right_key_col = right[right_col];
            for(size_t right_idx = 0; right_idx < right_rows; ++right_idx){
                value_t key_value = right_key_col[right_idx];
                if(key_value.is_int32()){
                    int32_t key = key_value.get_int32();
                    if(auto itr = hash_table.find(key); itr != nullptr){
                        for(size_t left_idx : *itr){

                            for(size_t output_col = 0; output_col < output_attrs.size(); ++output_col){
                                
                                auto [col_idx, _] = output_attrs[output_col];

                                if(col_idx < left.size()){
                                    results[output_col].push_back(left[col_idx][left_idx]);
                                }else{
                                    results[output_col].push_back(right[col_idx - left.size()][right_idx]);
                                }    
                            }    
                        }    
                    }    

                }        
            }        
              
            auto lookup_end = std::chrono::high_resolution_clock::now();
            total_lookup_time_ns += std::chrono::duration_cast<std::chrono::nanoseconds>(lookup_end - lookup_start).count();
        } else {

            const column_t& right_key_col = right[right_col];
            for(size_t row_idx = 0; row_idx < right_rows; ++row_idx){
                value_t key_value = right_key_col[row_idx];
                if(key_value.is_int32()){
                    int32_t key = key_value.get_int32();
                    hash_table.insert(key,row_idx);
                }

            }    
            
            auto insert_end = std::chrono::high_resolution_clock::now();
            total_insert_time_ns += std::chrono::duration_cast<std::chrono::nanoseconds>(insert_end - insert_start).count();
            auto lookup_start = std::chrono::high_resolution_clock::now();

            const column_t& left_key_col = left[left_col];
            for(size_t left_idx = 0; left_idx < left_rows; ++left_idx){
                value_t key_value = left_key_col[left_idx];
                if(key_value.is_int32()){
                    int32_t key = key_value.get_int32();
                    if(auto itr = hash_table.find(key); itr != nullptr){
                        for(size_t right_idx : *itr){

                            for(size_t output_col = 0; output_col < output_attrs.size(); ++output_col){
                                
                                auto [col_idx, _] = output_attrs[output_col];

                                if(col_idx < left.size()){
                                    results[output_col].push_back(left[col_idx][left_idx]);
                                }else{
                                    results[output_col].push_back(right[col_idx - left.size()][right_idx]);
                                }    
                            }    
                        }    
                    }    

                }        
            } 

            auto lookup_end = std::chrono::high_resolution_clock::now();
            total_lookup_time_ns += std::chrono::duration_cast<std::chrono::nanoseconds>(lookup_end - lookup_start).count();
        }
    }
};

ExecuteResult execute_hash_join(const Plan&          plan,
    const JoinNode&                                  join,
    const std::vector<std::tuple<size_t, DataType>>& output_attrs) {
    auto                           left_idx    = join.left;
    auto                           right_idx   = join.right;
    auto&                          left_node   = plan.nodes[left_idx];
    auto&                          right_node  = plan.nodes[right_idx];
    auto&                          left_types  = left_node.output_attrs;
    auto&                          right_types = right_node.output_attrs;
    auto                           left        = execute_impl(plan, left_idx);
    auto                           right       = execute_impl(plan, right_idx);
    std::vector<column_t> results(output_attrs.size());

    JoinAlgorithm join_algorithm{.build_left = join.build_left,
        .left                                = left,
        .right                               = right,
        .results                             = results,
        .left_col                            = join.left_attr,
        .right_col                           = join.right_attr,
        .output_attrs                        = output_attrs};

    //no need for switch, we always join on int32 now.
    join_algorithm.run<int32_t>();

    return results;
}

ExecuteResult execute_scan(const Plan&               plan,
    const ScanNode&                                  scan,
    const std::vector<std::tuple<size_t, DataType>>& output_attrs) {
    auto                           table_id = scan.base_table_id;
    auto&                          input    = plan.inputs[table_id];
    //new copy_scan from scan_late_mat.cpp
    return copy_scan_lm(input, output_attrs,table_id);
}

ExecuteResult execute_impl(const Plan& plan, size_t node_idx) {
    auto& node = plan.nodes[node_idx];
    return std::visit(
        [&](const auto& value) {
            using T = std::decay_t<decltype(value)>;
            if constexpr (std::is_same_v<T, JoinNode>) {
                return execute_hash_join(plan, value, node.output_attrs);
            } else {
                return execute_scan(plan, value, node.output_attrs);
            }
        },
        node.data);
}

ColumnarTable execute(const Plan& plan, [[maybe_unused]] void* context) {
    namespace views = ranges::views;
    
    // Reset profiling counters
    total_insert_time_ns = 0;
    total_lookup_time_ns = 0;
    
    auto ret        = execute_impl(plan, plan.root);     // vector<vector<value_t>> results

    // Print profiling results with nanosecond precision
    double insert_ms = total_insert_time_ns / 1000000.0;
    double lookup_ms = total_lookup_time_ns / 1000000.0;
    std::cerr << "\n[PROFILING] Insert: " << std::fixed << std::setprecision(3) << insert_ms 
              << " ms | Lookup: " << lookup_ms << " ms\n" << std::endl;

    // Get output types 
    auto ret_types = plan.nodes[plan.root].output_attrs
                   | views::transform([](const auto& v) { return std::get<1>(v); })
                   | ranges::to<std::vector<DataType>>();
    
    return column_to_table(ret, ret_types, plan.inputs);  // direct transformation from row-based vector<vector<value_t>> to ColumnarTable
}

void* build_context() {
    // Reset global counters at the start of each benchmark run
    global_insert_time_ns = 0;
    global_lookup_time_ns = 0;
    query_count = 0;
    return nullptr;
}

void destroy_context([[maybe_unused]] void* context) {
    // Print summary at the end of all queries
    if (query_count > 0) {
        double total_insert_ms = global_insert_time_ns / 1000000.0;
        double total_lookup_ms = global_lookup_time_ns / 1000000.0;
        double total_ms = total_insert_ms + total_lookup_ms;
        
        std::cerr << "\n" << std::string(60, '=') << std::endl;
        std::cerr << "SUMMARY ACROSS ALL " << query_count << " QUERIES:" << std::endl;
        std::cerr << std::string(60, '=') << std::endl;
        std::cerr << std::fixed << std::setprecision(2);
        std::cerr << "Total Insert Time:  " << total_insert_ms << " ms" << std::endl;
        std::cerr << "Total Lookup Time:  " << total_lookup_ms << " ms" << std::endl;
        std::cerr << "Total Hash(Insert + Lookup) Time:    " << total_ms << " ms" << std::endl;
        std::cerr << std::string(60, '=') << std::endl << std::endl;
    }
}

} // namespace Contest