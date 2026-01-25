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

#include "Unchained.hpp"
#include "tuple_collector.hpp"
#include "parallel_probing.hpp"
#include <fstream>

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
static long long global_query_time_us = 0;  // sum of query execution times in microseconds
static size_t total_memory_preallocated = 0;  // track preallocated memory
static size_t total_hashtable_memory = 0;      // track hash table memory (directory + tuples)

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
        size_t build_rows = build_left ? left_rows : right_rows;
        size_t probe_rows = build_left ? right_rows : left_rows;

        // Build side key column
        const column_t& build_key_col = build_left ? left[left_col] : right[right_col];

        // Probe side key column
        const column_t& probe_key_col = build_left ? right[right_col] : left[left_col];
        
        // 1. Parallel build phase
        
        // Start timer
        auto insert_start = std::chrono::high_resolution_clock::now();
        
        // Slab allocator for each thread 
        GlobalAllocator level1(build_rows);
        total_memory_preallocated += level1.get_total_preallocated();
        Slabs slabs = create_slabs(level1);

        // Parallel tuple collection with work stealing
        collect_tuples_parallel(slabs, build_key_col, build_rows);

        // Single thread partition merge 
        CollectedTuples collected = merge_partitions(slabs);

        // Build hash table in parallel
        UnchainedHashtable hash_table;
        hash_table.build_parallel(collected);
        total_hashtable_memory += hash_table.get_memory_usage();

        // end timer
        auto insert_end = std::chrono::high_resolution_clock::now();
        total_insert_time_ns += std::chrono::duration_cast<std::chrono::nanoseconds>(insert_end - insert_start).count();

        // 2. Parallel probe phase

        // start timer
        auto lookup_start = std::chrono::high_resolution_clock::now();

        parallel_probe(hash_table, probe_key_col, probe_rows, left, right,
                       build_left, output_attrs, results);

        
        // end timer
        auto lookup_end = std::chrono::high_resolution_clock::now();
        total_lookup_time_ns += std::chrono::duration_cast<std::chrono::nanoseconds>(lookup_end - lookup_start).count();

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
    
    // Track timing for total runtime calculation
    auto query_start = std::chrono::steady_clock::now();
    
    // Reset profiling counters
    total_insert_time_ns = 0;
    total_lookup_time_ns = 0;
    
    auto ret        = execute_impl(plan, plan.root);     // vector<vector<value_t>> results

    auto query_end = std::chrono::steady_clock::now();
    global_query_time_us += std::chrono::duration_cast<std::chrono::microseconds>(query_end - query_start).count();
    
    global_insert_time_ns += total_insert_time_ns;
    global_lookup_time_ns += total_lookup_time_ns;
    query_count++;
    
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
    global_query_time_us = 0;
    total_memory_preallocated = 0;
    total_hashtable_memory = 0;
    return nullptr;
}

void destroy_context([[maybe_unused]] void* context) {
    // Log experiment data to file only (no terminal output)
    if (query_count > 0) {
        double total_insert_ms = global_insert_time_ns / 1000000.0;
        double total_lookup_ms = global_lookup_time_ns / 1000000.0;
        double total_hash_ms = total_insert_ms + total_lookup_ms;
        long long total_runtime_ms = global_query_time_us / 1000;
        
        // Append experiment parameters to file
        std::ofstream exp_file("experiments.txt", std::ios::app);
        if (exp_file.is_open()) {
            exp_file << "--- Experiment Run ---\n\n";
            exp_file << "Parameters:\n";
            exp_file << "  PARTITION_NUM: " << PARTITION_NUM << "\n";
            exp_file << "  THREADS_NUM: " << THREADS_NUM << "\n";
            exp_file << "  SMALL_CHUNK_SIZE: " << (SMALL_CHUNK_SIZE / 1024) << " KB\n";
            exp_file << "  LARGE_CHUNK_SIZE: " << (LARGE_CHUNK_SIZE / (1024 * 1024)) << " MB\n";
            exp_file << "  PROBE_CHUNK_SIZE: " << PROBE_CHUNK_SIZE << "\n";
            exp_file << "  COLLECT_CHUNK_SIZE: " << COLLECT_CHUNK_SIZE << "\n\n";
            exp_file << "Total queries runtime: " << total_runtime_ms << " ms\n\n";
            exp_file << std::fixed << std::setprecision(2);
            exp_file << std::string(60, '=') << "\n";
            exp_file << "SUMMARY ACROSS ALL " << query_count << " QUERIES:\n";
            exp_file << std::string(60, '=') << "\n";
            exp_file << "Total Insert Time:  " << total_insert_ms << " ms\n";
            exp_file << "Total Lookup Time:  " << total_lookup_ms << " ms\n";
            exp_file << "Total Hash(Insert + Lookup) Time:    " << total_hash_ms << " ms\n";
            exp_file << std::string(60, '=') << "\n\n";
            exp_file.close();
        }

        // Log memory usage to memory.txt (overwrite mode)
        std::ofstream mem_file("memory.txt", std::ios::trunc);
        if (mem_file.is_open()) {
            double slab_mb = total_memory_preallocated / (1024.0 * 1024.0);
            double ht_mb = total_hashtable_memory / (1024.0 * 1024.0);
            double total_mb = slab_mb + ht_mb;
            
            mem_file << "--- Memory Report ---\n";
            mem_file << "Slab Allocator Preallocated: " << slab_mb << " MB\n";
            mem_file << "Hash Table (Directory + Tuples): " << ht_mb << " MB\n";
            mem_file << "Total Memory Used: " << total_mb << " MB\n";
            mem_file << "Queries: " << query_count << "\n";
            mem_file << "Avg Slab per Query: " << (slab_mb / query_count) << " MB\n";
            mem_file << "Avg Hash Table per Query: " << (ht_mb / query_count) << " MB\n";
            mem_file << "Avg Total per Query: " << (total_mb / query_count) << " MB\n";
            mem_file << std::string(40, '-') << "\n\n";
            mem_file.close();
        }
    }
}

} // namespace Contest