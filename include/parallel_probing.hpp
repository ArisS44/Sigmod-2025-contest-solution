#pragma once

#include "column_t.hpp"
#include "value_t.hpp"
#include <vector>
#include <memory>
#include <atomic>
#include <thread>
#include <array>
#include <tuple>
#include "Unchained.hpp"
#include "slab_allocator.hpp"

namespace Contest{

constexpr size_t WORK_CHUNK_SIZE = 1024;

struct thread_results{
    std::vector<column_t> columns;

    void init(size_t num_col){
        columns.clear();
        columns.reserve();
        for(size_t i = 0; i < num_col; ++i){
            columns.emplace_back();
        }
    }
};

//main parallel probe function
void parallel_probe(const UnchainedHashtable& hash_table,
                    const column_t& probe_key_col,
                    size_t probe_rows,
                    std::vector<column_t>& left,
                    std::vector<column_t>& right,
                    bool build_left,
                    const std::vector<std::tuple<size_t, DataType>>& output_attrs,
                    std::vector<column_t>& results);

//single threaded probe worker function called by each thread
void probe_worker(size_t thread_id,
                  const UnchainedHashtable &hash_table,
                  const column_t& probe_key_col,
                  size_t probe_rows,
                  std::vector<column_t>& left,
                  std::vector<column_t>& right,
                  bool build_left,
                  const std::vector<std::tuple<size_t, DataType>>& output_attrs,
                  std::atomic<size_t>& next_chunk,
                  size_t total_chunks,
                  thread_results &result);


//aggregate results from all threads into a final output
void aggregate_results(std::array<thread_results, THREADS_NUM>& thread_local_results, std::vector<column_t> &final_output);

}